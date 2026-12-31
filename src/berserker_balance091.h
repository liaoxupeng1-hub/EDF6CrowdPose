#pragma once
// Included within actorProbe::berserk87. Switch only the CPU hint, never
// the matrix admission rule, the native sample rate, writes or callbacks.
static bool balance91=false;
namespace paired91 {
constexpr unsigned blockSize=509;
struct Count {u64 units,calls,native,timed,ok,spread,hinted;};
struct Plan {
    u32 last;
    bool known,on;
    Count arm[2];
};
struct Schedule {
    Plan plan[2];
    u32 salt,block,inBlock;
    bool seeded;
};
static thread_local Schedule sched{};
static_assert(sizeof(Schedule)<=320);
// Independent of the low bits of the xorshift used by the sparse observer.
// Both members of a numbered pair get opposite arms, even at a log boundary.
static inline bool decision(u32 id,u32 salt,unsigned source){
    u32 v=(id>>1)^salt^(source?0x9ac9c06bu:0xd02a4537u);
    v=(v^(v>>16))*0x7feb352du;
    v=(v^(v>>15))*0x846ca68bu;
    return ((v^(v>>16)^id)&1u)!=0;
}
static inline Count* assign(bool& on,u32 seed,bool control,bool timed){
    auto& s=sched;
    if(!s.seeded){s.seeded=true;s.salt=seed^GetCurrentThreadId();}
    const auto& w=targets::window;
    const unsigned source=w.active&&w.depth==1?0u:1u;
    const auto id=source?s.block:w.step;
    if(source&&++s.inBlock==blockSize){s.inBlock=0;++s.block;}
    auto& p=s.plan[source];
    if(!p.known||p.last!=id){
        p.known=true;p.last=id;p.on=decision(id,s.salt,source);
        ++p.arm[p.on].units;
    }
    on=p.on;
    auto& c=p.arm[on];
    ++c.calls;c.native+=control;c.timed+=timed&&!control;
    return &c;
}
static inline void complete(Count* c,bool ok,bool spread,bool on){
    if(!c||!ok)return;
    ++c->ok;c->spread+=spread;c->hinted+=on&&spread;
}
static __attribute__((noinline)) void output(ProbeLog& log,u64 up,u64 span,u64 hz){
    for(unsigned source=0;source<2;++source){
        auto& p=sched.plan[source];
        for(unsigned arm=0;arm<2;++arm){
            auto& c=p.arm[arm];if(!c.calls)continue;
            char text[416];
            snprintf(text,sizeof text,"BERSERK_BAL tid=%lu up=%llu span=%llu hz=%llu source=%u arm=%u units=%llu calls=%llu native=%llu timed=%llu ok=%llu spread=%llu hinted=%llu",
                GetCurrentThreadId(),up,span,hz,source,arm,c.units,c.calls,c.native,c.timed,c.ok,c.spread,c.hinted);
            log.line(text);c={};
        }
        // Log segments are local. A partially consumed block is NOT restarted.
        p.known=false;
    }
}
}
