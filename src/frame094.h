#pragma once
// One frame = between two successive FIRST tick polls on this thread.
// No additional query to the game's stateful clock; no change to sleep,
// jobs, step count or event handling. A partial first/last frame isn't used.
#include "lead095.h"
namespace roster96 {static void report(ProbeLog&,u64);}
namespace bomb97 {static void report(ProbeLog&,u64);}
namespace area97 {static void report(ProbeLog&,u64);}
namespace parts97 {static void report(ProbeLog&,u64);}
namespace contact98 {static void report(ProbeLog&,u64);}
namespace blast98 {static void report(ProbeLog&,u64);}
namespace actorProbe::berserk87::rows98 {static void report(ProbeLog&,u64);}
namespace frame94 {
constexpr u32 gate=0x11a2f4f,retry=0x11a2f6b,systemSite=0x705715,recordSite=0x1198fa4,fenceSite=0x11a305a;
constexpr u32 pollTarget=0x11dae60,systemTarget=0x1198da0,recordTarget=0x11978d0,fenceTarget=0x111cc20;
using Poll=u64(*)();
using System=u64(*)(u8*,float,u32);
using Record=u64(*)(u8*,u8,u8);
using Fence=u64(*)(u8*);
static bool enabled=false;
static u64 frequency=0;
// Costs in ticks. The eight disjoint fields below plus report and outside
// sum to elapsed. system is a parent, never added to those costs again.
struct Cost {
    u64 pace,record,lead,pre,objects,post,rest,fence,report,outside;
    u64 system,elapsed;
    u64 steps,records,starts,ends,blocks,retries;
};
#include "route097.h"
#include "render_wait097.h"
struct Frame {
    Cost a;
    sync97::Ticket sync;
    route97::Step now;
    route97::Sample innerStats;
    bool timingCall;
    lead95::Marks marks;
    lead95::Summary timing;
    u64 start,waitStart,leadStart,blockStart;
    bool pending,inside,bad,hasSystem,hasFence;
};
struct Totals {
    u64 count,ge25,ge33,ge50,ge100;
    Cost a;
};
struct Window{
    Totals groups[4];
    Cost peak;
    lead95::Summary timing;
    u64 invalid,inactive,gap,ignoredTicks,n;
    route97::Extra extended;
    sync97::Sample sync,late;
};
struct State {
    Frame f;
    Window sum;
    u64 time,at,cpu;
    unsigned nesting;
    bool cpuValid;
};
static thread_local State state{};
struct Preserve {
    DWORD error=GetLastError();
    unsigned csr=_mm_getcsr();
    ~Preserve(){_mm_setcsr(csr);SetLastError(error);}
};
static inline u64 clock(){LARGE_INTEGER q;QueryPerformanceCounter(&q);return u64(q.QuadPart);}
static inline bool cpuTime(u64& out){
    FILETIME a,b,k,u;
    if(!GetThreadTimes(GetCurrentThread(),&a,&b,&k,&u))return false;
    out=((u64(k.dwHighDateTime)<<32)|k.dwLowDateTime)+((u64(u.dwHighDateTime)<<32)|u.dwLowDateTime);
    return true;
}
#include "step099.h"
static inline void add(Cost& a,const Cost& b){
    a.pace+=b.pace;a.record+=b.record;a.lead+=b.lead;a.pre+=b.pre;
    a.objects+=b.objects;a.post+=b.post;a.rest+=b.rest;a.fence+=b.fence;
    a.report+=b.report;a.outside+=b.outside;a.system+=b.system;a.elapsed+=b.elapsed;
    a.steps+=b.steps;a.records+=b.records;a.starts+=b.starts;a.ends+=b.ends;a.blocks+=b.blocks;a.retries+=b.retries;
}
static inline void finish(Frame& f,Window& w,u64 now,u64 hz){
    if(!f.start)return;
    auto& a=f.a;
    if(now<f.start){++w.invalid;return;}
    a.elapsed=now-f.start;
    const u64 inner=a.record+a.lead+a.pre+a.objects+a.post;
    const u64 known=a.pace+a.system+a.fence+a.report;
    if(f.bad||f.inside||f.blockStart||f.pending||a.starts!=a.ends||a.blocks>a.starts||inner>a.system||known>a.elapsed||!a.elapsed){
        ++w.invalid;w.ignoredTicks+=a.elapsed;return;
    }
    if(!f.hasSystem||!f.hasFence||!a.steps||(!a.starts&&!a.ends&&!a.blocks)){
        ++w.inactive;w.ignoredTicks+=a.elapsed;return;
    }
    a.rest=a.system-inner;a.outside=a.elapsed-known;
    if(a.elapsed>hz/4){
        ++w.gap;w.ignoredTicks+=a.elapsed;
        w.late.add(f.sync,0,a.fence);
        if(route97::on){
            auto& x=w.extended;add(x.gaps,a);
            if(x.worst.elapsed<a.elapsed)x.worst=a;
            x.slow.merge(f.innerStats);x.lead.merge(f.timing);
        }
        return;
    }
    w.sync.add(f.sync,0,a.fence);
    if(route97::on)w.extended.valid.merge(f.innerStats);
    auto& g=w.groups[a.steps>=3?3:unsigned(a.steps)];
    ++g.count;++w.n;
    g.ge25+=a.elapsed*1000>=hz*25;g.ge33+=a.elapsed*1000>=hz*33;
    g.ge50+=a.elapsed*1000>=hz*50;g.ge100+=a.elapsed*1000>=hz*100;
    add(g.a,a);
    if(lead95::requested)w.timing.merge(f.timing);
    if(w.peak.elapsed<a.elapsed)w.peak=a;
}
static void detail(ProbeLog& log,const char* kind,u64 up,unsigned band,const Cost& c,const Totals& g){
    char b[1056];
    snprintf(b,sizeof b,"%s tid=%lu up=%llu band=%u n=%llu ge25=%llu ge33=%llu ge50=%llu ge100=%llu steps=%llu records=%llu starts=%llu ends=%llu blocks=%llu retries=%llu elapsed=%llu system=%llu pace=%llu record=%llu lead=%llu pre=%llu objects=%llu post=%llu rest=%llu fence=%llu report=%llu outside=%llu",
        kind,GetCurrentThreadId(),up,band,g.count,g.ge25,g.ge33,g.ge50,g.ge100,
        c.steps,c.records,c.starts,c.ends,c.blocks,c.retries,c.elapsed,c.system,c.pace,c.record,c.lead,c.pre,c.objects,c.post,c.rest,c.fence,c.report,c.outside);
    log.line(b);
}
static __attribute__((noinline)) void output(State& s,u64 now,u64 up){
    auto& w=s.sum;u64 cpu=0;
    const bool ok=cpuTime(cpu);
    const bool measured=ok&&s.cpuValid&&cpu>=s.cpu;
    ProbeLog log;char b[480];
    snprintf(b,sizeof b,"FRAME_BUDGET tid=%lu up=%llu span=%llu hz=%llu ticks=%llu n=%llu invalid=%llu inactive=%llu gap=%llu ignored=%llu cpu_ok=%u cpu100=%llu",
        GetCurrentThreadId(),up,up-s.time,frequency,now-s.at,w.n,w.invalid,w.inactive,w.gap,w.ignoredTicks,unsigned(measured),measured?cpu-s.cpu:0ULL);
    log.line(b);
    for(unsigned i=1;i<=3;i++)if(w.groups[i].count)detail(log,"FRAME_BAND",up,i,w.groups[i].a,w.groups[i]);
    if(w.n)detail(log,"FRAME_PEAK",up,0,w.peak,Totals{1,0,0,0,0,{}});
    if(lead95::requested&&w.n)w.timing.report(log,up);
    if(route97::on){
        const auto& x=w.extended;
        if(w.n)x.valid.print(log,up,"COMBAT_INNER");
        if(w.gap){
            detail(log,"GAP_TOTAL",up,0,x.gaps,Totals{w.gap,w.gap,w.gap,w.gap,w.gap,{}});
            detail(log,"GAP_PEAK",up,0,x.worst,Totals{1,1,1,1,1,{}});
            x.lead.report(log,up,"GAP_PHASES");
            x.slow.print(log,up,"GAP_INNER");
        }
    }
    w.sync.print(log,up,"RENDER_SIGNAL");w.late.print(log,up,"GAP_SIGNAL");
    step99::output(log,up);
    roster96::report(log,up);
    bomb97::report(log,up);
    parts97::report(log,up);
    area97::report(log,up);
    nav98::report(log,up);
    particle98::report(log,up);
    contact98::report(log,up);
    blast98::report(log,up);
    actorProbe::berserk87::rows98::report(log,up);
    s.cpu=cpu;s.cpuValid=ok;s.sum={};s.time=up;s.at=now;
}
static inline void boundary(State& s){
    Preserve env;
    watch99::next();
    const u64 now=clock(),up=GetTickCount64();
    finish(s.f,s.sum,now,frequency);s.f={};s.f.start=now;
    if(nav98::noticePending()){
        watch99::Scope report(watch99::report);
        nav98::publishNotice(up);
        s.f.a.report=clock()-now;
    }
    if(!s.at){
        s.at=now;s.time=up;s.cpuValid=cpuTime(s.cpu);
    }else if(up-s.time>=5000){
        watch99::Scope report(watch99::report);
        output(s,now,up);s.f.a.report=clock()-now;
    }
}
struct Guard{
    State& s;
    explicit Guard(State& ref):s(ref){++s.nesting;}
    ~Guard(){--s.nesting;}
};
// Only the initial poll is a boundary. Charge from a zero result until
// the retry that obtains steps, excluding the initial QPC-based poll itself.
template<bool First> static u64 poll(){
    auto& s=state;Guard g(s);const auto raw=Poll(base+pollTarget);
    if(s.nesting!=1){s.f.bad=true;return raw();}
    if constexpr(First)boundary(s);
    auto& f=s.f;
    if constexpr(!First)watch99::publish(watch99::pace);
    const auto result=raw();
    Preserve env;
    if(u32(result))watch99::publish(watch99::outside);
    if(!f.start)return result;
    if constexpr(First){
        if(!u32(result)){f.pending=true;f.waitStart=clock();}
    }else{
        if(!f.pending)f.bad=true;
        else{
            ++f.a.retries;
            if(u32(result)){f.a.pace=clock()-f.waitStart;f.pending=false;}
        }
    }
    return result;
}
static inline u64 startClock(){Preserve env;return clock();}
static u64 update(u8* sys,float dt,u32 steps){
    auto& s=state;auto& f=s.f;Guard g(s);const auto raw=System(base+systemTarget);
    if(!f.start)return raw(sys,dt,steps);
    if(s.nesting!=1||f.hasSystem||f.hasFence||f.pending){f.bad=true;return raw(sys,dt,steps);}
    watch99::Scope tag(watch99::system);
    f.hasSystem=true;f.inside=true;f.a.steps=steps;
    struct Exit{Frame& f;~Exit(){f.inside=false;}}leave{f};
    const auto t=startClock();
    auto result=raw(sys,dt,steps);
    Preserve env;f.a.system=clock()-t;
    return result;
}
static u64 record(u8* sys,u8 flag,u8 slot){
    auto& s=state;auto& f=s.f;Guard g(s);const auto raw=Record(base+recordTarget);
    if(!f.inside)return raw(sys,flag,slot);
    if(s.nesting!=2||f.a.records||f.a.starts){f.bad=true;return raw(sys,flag,slot);}
    watch99::publish(watch99::record);
    const auto t=startClock();const auto result=raw(sys,flag,slot);
    watch99::advance(1,watch99::lead);
    Preserve env;const auto now=clock();
    ++f.a.records;f.a.record=now-t;f.leadStart=now;
    return result;
}
#include "render_signal097.h"
static u64 fence(u8* renderer){
    auto& s=state;auto& f=s.f;Guard g(s);const auto raw=Fence(base+fenceTarget);
    if(!f.start)return raw(renderer);
    if(s.nesting!=1||f.hasFence||f.pending){f.bad=true;return raw(renderer);}
    watch99::Scope tag(watch99::fence);
    f.hasFence=true;
    const auto t=startClock();
    u64 result;
    if(sync97::active){
        sync97::Scope guard(&f.sync);
        result=raw(renderer);
    }else result=raw(renderer);
    Preserve env;const auto finishTime=clock();f.a.fence=finishTime-t;
    if(sync97::timing){
        if(f.sync.start<t||f.sync.stop<t)f.sync.invalid=true;
        else {f.sync.start-=t;f.sync.stop-=t;}
    }
    return result;
}
// Reuse measurements from phase92. Lead is AFTER recording or the previous
// post phase, up to the next pre phase. It includes several game subsystems.
static inline void phase(unsigned which,u64 begin,u64 end){
    if(!enabled)return;
    auto& f=state.f;
    if(!f.inside)return;
    if(state.nesting!=1||f.blockStart||end<begin){f.bad=true;return;}
    if(which==1){
        if(f.a.starts!=f.a.ends)f.bad=true;
        if(f.leadStart){
            if(begin<f.leadStart)f.bad=true;
            else {
                f.a.lead+=begin-f.leadStart;
                if(lead95::requested){
                    const auto missed=f.timing.missed;
                    f.timing.record(f.marks,f.leadStart,begin);
                    if(route97::on){
                        f.innerStats.add(f.now,begin-f.leadStart,missed==f.timing.missed);
                        f.now={};
                    }
                }
            }
        }
        f.marks={};f.leadStart=0;++f.a.starts;f.a.pre+=end-begin;
    }else{
        if(f.a.starts!=f.a.ends+1)f.bad=true;
        ++f.a.ends;f.a.post+=end-begin;f.leadStart=end;
    }
}
#include "marks096.h"
#include "route_calls097.h"
static inline void objectBoundary(bool begin){
    if(!enabled)return;
    auto& f=state.f;
    if(!f.inside)return;
    if(state.nesting!=1||f.a.starts!=f.a.ends+1||begin==bool(f.blockStart)){f.bad=true;return;}
    if(begin){
        watch99::publish(watch99::objects);
        f.blockStart=startClock();
        step99::start(step99::body,f.blockStart);
    }
    else{
        const u64 now=startClock();
        step99::end(step99::body,now);
        watch99::publish(watch99::system);
        f.a.objects+=now-f.blockStart;
        ++f.a.blocks;f.blockStart=0;
    }
}
static bool valid(){
    return crowd::sig(0x705705,46,0x0fbb9bac)&&crowd::sig(0x1198f8f,42,0xa44fc61c)&&
           crowd::sig(0x11a3040,43,0x34189983)&&crowd::sig(systemTarget,79,0xa0f1a7f9)&&
           crowd::sig(recordTarget,68,0x4efcb1b2)&&crowd::sig(fenceTarget,399,0xeb6ad48a)&&
           crowd::sig(0x11a2f43,64,0x74a88b52)&&crowd::sig(pollTarget,97,0x1df5e0fd);
}
static bool install(){
    LARGE_INTEGER hz{};
    if(!logging||!valid()||!QueryPerformanceFrequency(&hz)||hz.QuadPart<=0||u64(hz.QuadPart)>~u64(0)/1000)return false;
    frequency=u64(hz.QuadPart);
    Edit e[]={{gate,5,(ptr)poll<true>},{retry,5,(ptr)poll<false>},{systemSite,5,(ptr)update},
              {recordSite,5,(ptr)record},{fenceSite,5,(ptr)fence}};
    enabled=commitEdits(e,5,valid);
    return enabled;
}
}
