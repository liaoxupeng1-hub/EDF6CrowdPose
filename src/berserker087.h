#pragma once
// Included inside actorProbe. Only the 343E06 -> 53EA65 -> 317B9E chain.
// The other callers of 317B20 retain both native operations. No object
// pointer or eligibility result survives the current synchronous call.
namespace berserk87 {
constexpr u32 outer=0x343e06,body=0x317b9e,poseSite=0x317b88;
struct Type { u32 table,update; };
constexpr Type roots[]={{0x17ada78,0x34f280},{0x17ae088,0x350e80},{0x17ae968,0x343de0},
    {0x17aed50,0x358b20},{0x17af200,0x35bcd0},{0x17af9f8,0x350e80},{0x17ac4b8,0x343de0}};
constexpr unsigned derived=6;
static bool optimize=false,probe=false;
static bool valid(){
    // Include the actual stack allocation sequences. No changes to
    // 317B20, its listener, its controller, or the group finish itself.
    if(!crowd::sig(0x343de0,60,0x93e55040)||!crowd::sig(0x53ea50,276,0xb96bfcf6)||
       !crowd::sig(0x317b20,635,0xe5e61fa0)||!crowd::sig(0x6edca0,43,0xf624a190)||
       !crowd::sig(0x1100b90,61,0x2aa6258e)||!crowd::sig(0x6ed800,1170,0x5baf1021)||
       !crowd::sig(0x511c0,758,0xfd55aae2)||!crowd::sig(0x109b50,42,0x2e78e3b8)||
       !foot86::currentSites())return false;
    for(auto r:roots)if(get<ptr>(base,r.table+40)!=base+r.update)return false;
    return true;
}
static inline int family(u8* actor){
    const auto raw=get<uintptr_t>(actor,0)-uintptr_t(base);
    for(int i=0;i<7;i++)if(raw==roots[i].table)return i;
    return -1;
}
#include "berserker_hint090.h"
#include "berserker_balance091.h"
struct Row {
    u64 calls,samples,pose,poseTicks,proxy,old,oldTicks,trial,trialTicks,ok,used;
    u64 shape,mixed,mode2,mode4,firstSum,layout,numeric,foreign,finishTicks,workTicks;
};
struct Meter {
    // Index 0 = group absent, 65 = more than 64. Exact other slot counts.
    Row rows[7][66];u64 start,events,reentry,refused;u32 seed;
};
static thread_local Meter meter{};
struct Scope {
    u8* actor;u8* tick;uintptr_t sp;
    unsigned who;bool sample,control,inside=false,done=false;
    u64 poseTicks=0;bool posed=false;
};
static thread_local Scope* current=nullptr;
static thread_local unsigned depth=0;
struct Restore {Scope* saved;~Restore(){current=saved;}};
static __attribute__((noinline)) void flush(Meter& m,u64 up){
    const auto csr=_mm_getcsr();const DWORD lastError=GetLastError();
    LARGE_INTEGER freq;char line[976];
    if(QueryPerformanceFrequency(&freq)&&freq.QuadPart>0){
        ProbeLog log;
        foot86::gap89::output(log,1,up,up-m.start,u64(freq.QuadPart));
        for(unsigned i=0;i<7;i++)for(unsigned j=0;j<66;j++){
            auto& r=m.rows[i][j];if(!r.calls)continue;
            snprintf(line,sizeof line,"BERSERK tid=%lu up=%llu span=%llu hz=%llu table=%lu slots=%u calls=%llu samples=%llu pose=%llu pose_ticks=%llu proxy=%llu old=%llu old_ticks=%llu trial=%llu trial_ticks=%llu ok=%llu used=%llu shape=%llu mixed=%llu mode2=%llu mode4=%llu first_sum=%llu layout=%llu numeric=%llu foreign=%llu finish_ticks=%llu work_ticks=%llu",
                GetCurrentThreadId(),up,up-m.start,u64(freq.QuadPart),roots[i].table,j,
                r.calls,r.samples,r.pose,r.poseTicks,r.proxy,r.old,r.oldTicks,r.trial,r.trialTicks,
                r.ok,r.used,r.shape,r.mixed,r.mode2,r.mode4,r.firstSum,r.layout,r.numeric,r.foreign,
                r.finishTicks,r.workTicks);
            log.line(line);r={};
        }
        if(prefetch90)hint90::output(log,up,up-m.start,u64(freq.QuadPart));
        if(prefetch90&&balance91)paired91::output(log,up,up-m.start,u64(freq.QuadPart));
        snprintf(line,sizeof line,"BERSERK_SCOPE tid=%lu up=%llu span=%llu hz=%llu events=%llu nested=%llu refused=%llu",
            GetCurrentThreadId(),up,up-m.start,u64(freq.QuadPart),m.events,m.reentry,m.refused);
        log.line(line);m.events=m.reentry=m.refused=0;m.start=up;
    }
    _mm_setcsr(csr);SetLastError(lastError);
}
static inline bool unchanged(const Scope& s){
    const auto r=roots[s.who];
    return get<ptr>(s.actor,0)==base+r.table&&get<ptr>(base,r.table+40)==base+r.update&&
        get<u64>(base,0x53ea50)==0x74894808245c8948ULL&&
        get<u32>(base,0x53ea65)==0xdd90b6e8&&base[0x53ea69]==0xff&&
        get<u64>(base,0x317b20)==0x74894808245c8948ULL;
}
static inline Scope* match(u8* actor,u8* tick,uintptr_t sp){
    auto s=current;
    // 53EA50 consumes 48h, 317B20 consumes E8h, plus three return
    // addresses. Test the stack delta *before* touching any parent word.
    if(!s||s->inside||s->done||actor!=s->actor||tick!=s->tick||
       sp+0x148!=s->sp||get<ptr>((u8*)sp,0xf0)!=base+0x53ea6a||!unchanged(*s))return nullptr;
    return s;
}
static inline Row& record(Scope& s,unsigned n){
    auto& r=meter.rows[s.who][n];++r.calls;
    if(s.sample){
        ++r.samples;r.pose+=s.posed;r.poseTicks+=s.poseTicks;
    }
    return r;
}
static __attribute__((noinline)) void enter(u8* actor,u8* tick){
    auto fn=Action(base+0x53ea50);
    struct Leave {~Leave(){--depth;}} leave;
    Restore restore{current};
    if(++depth!=1){
        if(probe)++meter.reentry;
        current=nullptr;return fn(actor,tick);
    }
    int k=actor&&tick?family(actor):-1;
    if(k<0||(k==int(derived)&&!probe))return fn(actor,tick);
    Scope s{actor,tick,0,unsigned(k),false,false};
    if(probe){
        auto& m=meter;
        const auto now=GetTickCount64();
        if(!m.start){m.start=now;m.seed=(0xe980b463u^GetCurrentThreadId())|1u;}
        else if(now-m.start>=5000&&m.events)flush(m,now);
        ++m.events;
        auto& v=m.seed;v^=v<<13;v^=v>>17;v^=v<<5;
        s.sample=(v&63u)==0;s.control=s.sample&&(v&64u);
    }
    current=&s;
    asm volatile("mov %%rsp,%0":"=m"(s.sp)::"memory");
    fn(actor,tick);
    current=nullptr;
    if(probe&&!s.done)record(s,0);
}
using Result=foot86::Result;
struct Audit {foot86::gap89::Gap gap{};hint90::Choice hint{};int active=0,mode=0,first=0,width=4;u64 finish=0;};
#include "actor098.h"
static Result prepare(u8* c,proxy::Batch<64>& work,Audit& a,bool baseline){
    const auto n=get<u64>(c,0x88);
    if(n<4||n>64)return Result::shape;
    auto parts=get<u8*>(c,0x78);
    if(!foot86::range(uintptr_t(parts),n*192))return Result::layout;
    uintptr_t lo=UINTPTR_MAX,hi=0;
    if(rows98::ahead&&!baseline&&(n==45||n==47)){
        const auto result=rows98::collect45(parts,unsigned(n),work,a,lo,hi);
        if(result!=Result::ok)return result;
    }else for(unsigned i=0;i<n;i++){
        auto p=parts+192*i;
        if(!p[0xa4])continue;
        const auto mode=get<int>(p,0x9c);
        if(mode!=1){a.mode=mode;a.first=int(i)+1;return Result::mixed;}
        const auto dest=get<uintptr_t>(p,0xb0);
        if(!foot86::range(dest,160)||(dest&15))return Result::layout;
        lo=std::min(lo,dest+96);hi=std::max(hi,dest+160);
        work.nodes[a.active]=(u8*)dest;
        work.inputs[a.active++]={get<const float*>(p,8),nullptr};
    }
    if(a.active<4)return Result::shape;
    // Conservative union span. No per-pair search, no speculative writes.
    const rows98::Range span{lo,hi,work,a};
    if(!span.clear(c,512)||!span.clear(parts,n*192))return Result::layout;
    if(rows98::enabled&&!baseline&&a.active>=8){
        if(rows98::wide&&a.active>=9){a.width=16;return rows98::broad(c,span);}
        a.width=8;return rows98::narrow(c,span);
    }
    return rows98::readAndCompute<rows98::Four>(c,span);
}
static __attribute__((noinline)) Result attempt(Scope& s,u8* c,Audit& a,bool timed,bool baseline,rows98::Stamp* stage){
    // Only reached after the native reverse sync, pose and final n check.
    if(!foot86::currentSites())return Result::foreign;
    const auto csr=_mm_getcsr();
    if((csr&0x1f80)!=0x1f80)return Result::numeric;
    proxy::Batch<64> work;
    const auto state=prepare(c,work,a,baseline);
    if(state!=Result::ok){
        if(state==Result::numeric)_mm_setcsr(csr);
        return state;
    }
    auto scene=get<u8*>(c,0xc0);if(!scene){_mm_setcsr(csr);return Result::layout;}
    if(!unchanged(s)||!foot86::currentSites()){
        _mm_setcsr(csr);return Result::foreign;
    }
    if(stage)stage->prepared=ant::clockTicks();
    auto group=c+0x110;
    Sync(base+0xdac5b0)(get<u8*>(scene,0x58));
    for(int i=0;i<a.active;i++)
        foot86::Put(base+0x109b50)(group,work.nodes[i],work.results[i].v);
    a.hint.afterWrites(group,work.nodes,a.active,timed||(balance91&&probe));
    const auto start=(timed||stage)?ant::clockTicks():0;
    if(stage)stage->submitted=start;
    Sync(base+0x109b80)(group);
    if(stage)stage->finished=ant::clockTicks();
    if(timed)a.finish=ant::clockTicks()-start;
    Sync(base+0xdb04b0)(get<u8*>(get<u8*>(c,0xc0),0x58));
    return Result::ok;
}
static __attribute__((used,noinline)) void doBody(u8* c,u8* actor,u8* tick,uintptr_t sp){
    auto fn=Sync(base+0x6ed800);
    auto s=match(actor,tick,sp);
    if(!s||c!=s->actor+0xd80){
        if(probe&&current)++meter.refused;
        return fn(c);
    }
    s->done=true;
    const bool timed=probe&&s->sample;
    const auto start=timed?ant::clockTicks():0;
    const auto n=get<u64>(c,0x88);
    bool trial=s->who<derived&&optimize&&!s->control;
    Audit a;
    paired91::Count* coverage=nullptr;
    if(prefetch90&&s->who<derived&&optimize&&(n==45||n==47)){
        a.hint.enabled=trial;
        if(balance91&&probe)
            coverage=paired91::assign(a.hint.on,u32(meter.start),s->control,timed);
        else
            a.hint.on=!timed||(meter.seed&128u);
    }
    rows98::Sample rows;
    if(rows98::clock&&!probe&&trial)rows.begin(s->who,n);
    rows98::Stamp costs;
    if(rows.arm<2&&rows98::details)rows.stage=&costs;
    const auto path=trial?attempt(*s,c,a,timed,rows.arm==0,rows.stage):Result::shape;
    if(path!=Result::ok){
        if(rows.stage)costs.rejected=ant::clockTicks();
        fn(c);
    }
    rows.end(a,path);
    if(!probe)return;
    const auto delta=timed?ant::clockTicks()-start:0;
    paired91::complete(coverage,path==Result::ok,a.hint.spread,a.hint.on);
    auto& r=record(*s,n>64?65:unsigned(n));
    if(!timed)return;
    ++r.proxy;
    if(!trial){++r.old;r.oldTicks+=delta;return;}
    ++r.trial;r.trialTicks+=delta;
    foot86::gap89::sample(1,a.gap.state,path==Result::ok);
    if(a.hint.enabled)hint90::sample(s->who,unsigned(n),a.hint,path,a.active,delta,a.finish);
    switch(path){
        case Result::ok:++r.ok;r.used+=a.active;r.workTicks+=delta;r.finishTicks+=a.finish;break;
        case Result::shape:++r.shape;break;
        case Result::mixed:++r.mixed;r.mode2+=a.mode==2;r.mode4+=a.mode==4;r.firstSum+=a.first;break;
        case Result::layout:++r.layout;break;
        case Result::numeric:++r.numeric;break;
        case Result::foreign:++r.foreign;break;
    }
}
static __attribute__((used,noinline)) void doPose(u8* sk,u8* src,u8* actor,uintptr_t sp){
    auto fn=Action(base+0x1100b90);
    auto s=current;
    if(!s||!s->sample||s->posed||!match(actor,s->tick,sp)||sk!=actor+0x940||src!=actor+0x860)return fn(sk,src);
    s->inside=true;
    const auto t=ant::clockTicks();fn(sk,src);s->poseTicks=ant::clockTicks()-t;
    s->inside=false;s->posed=true;
}
static __attribute__((naked,noinline)) void proxyEntry(){
    asm volatile("mov %%r14,%%rdx\n\tmov %%rdi,%%r8\n\tmov %%rsp,%%r9\n\tjmp %c0"::"i"(doBody));
}
static __attribute__((naked,noinline)) void poseEntry(){
    asm volatile("mov %%r14,%%r8\n\tmov %%rsp,%%r9\n\tjmp %c0"::"i"(doPose));
}
static bool install(){
    if(!valid())return false;
    Edit e[]={{outer,5,(ptr)enter},{body,5,(ptr)proxyEntry},{poseSite,5,(ptr)poseEntry}};
    return commitEdits(e,probe?3:2,valid);
}
}
