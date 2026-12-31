#pragma once
// Inside actorProbe::berserk87. A hint is local to ONE successful action.
// Keep the complete native 109B80 call and the original three dispatch sites.
static bool prefetch90=false;
namespace hint90 {
struct Choice {
    bool enabled=false,on=false,spread=false;
    inline void afterWrites(u8* group,u8* const* targets,int count,bool timed){
        if(!enabled||count<16||count>64||(!on&&!timed))return;
        // Both timed arms include this test in their entire elapsed budget.
        // Do not save any body, group, actor, ID or world after returning.
        spread=nodes::spread(group);
        if(on&&spread){
            const nodes::Feed once{targets,count,nullptr,true};
            nodes::warm(&once);
        }
    }
};
// Counters are touched only outside the timed interval, on trial samples.
// Group rare active counts in a tail bucket if the exact-key budget is full.
struct Count {
    u64 ticks,finish,peak;
    u32 calls,ok,shape,mixed,layout,numeric,foreign;
    u8 who,slots,arm,active,spread;
};
struct Storage {
    Count exact[48],tail[derived][2][2];
    unsigned length;
};
static_assert(sizeof(Storage)<=5120);
static thread_local Storage stats{};
static inline Count& bucket(unsigned who,unsigned n,bool on,unsigned active,unsigned dispersion){
    auto& s=stats;
    for(unsigned j=0;j<s.length;j++){
        auto& c=s.exact[j];
        if(c.who==who&&c.slots==n&&c.arm==on&&c.active==active&&c.spread==dispersion)return c;
    }
    const bool overflow=s.length==48;
    auto& c=overflow?s.tail[who][n==47][on]:s.exact[s.length++];
    c.who=u8(who);c.slots=u8(n);c.arm=on;
    c.active=overflow?0:u8(active);c.spread=overflow?2:u8(dispersion);
    return c;
}
static __attribute__((noinline)) void sample(unsigned who,unsigned n,const Choice& h,foot86::Result result,int active,u64 dt,u64 finish){
    using R=foot86::Result;
    auto& c=bucket(who,n,h.on,result==R::ok?unsigned(active):0u,h.spread);
    ++c.calls;c.ticks+=dt;c.peak=std::max(c.peak,dt);c.finish+=finish;
    switch(result){
        case R::ok:++c.ok;break;
        case R::shape:++c.shape;break;
        case R::mixed:++c.mixed;break;
        case R::layout:++c.layout;break;
        case R::numeric:++c.numeric;break;
        case R::foreign:++c.foreign;break;
    }
}
static __attribute__((noinline)) void output(ProbeLog& log,u64 up,u64 span,u64 hz){
    auto& s=stats;
    auto emit=[&](Count& c){
        if(!c.calls)return;
        char text[576];
        snprintf(text,sizeof text,"BERSERK_HINT tid=%lu up=%llu span=%llu hz=%llu table=%lu slots=%u arm=%u active=%u spread=%u calls=%lu ok=%lu ticks=%llu finish_ticks=%llu peak=%llu shape=%lu mixed=%lu layout=%lu numeric=%lu foreign=%lu",
            GetCurrentThreadId(),up,span,hz,roots[c.who].table,unsigned(c.slots),unsigned(c.arm),unsigned(c.active),unsigned(c.spread),
            c.calls,c.ok,c.ticks,c.finish,c.peak,c.shape,c.mixed,c.layout,c.numeric,c.foreign);
        log.line(text);c={};
    };
    for(unsigned i=0;i<s.length;i++)emit(s.exact[i]);
    if(s.length==48)for(auto& who:s.tail)for(auto& n:who)for(auto& a:n)emit(a);
    s.length=0;
}
}
