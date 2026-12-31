#pragma once
// Optional Test-only observations. Both +38 dispatches precede the +28
// StepTargets scope. Do not pass its index to the troop AI. Never hold
// a task, soldier, target, world or result pointer beyond its own call.
namespace aim87 {
constexpr u32 findSite=0x59777b,worldSite=0x597ac8;
using World=void(*)(u8*,u8*,u8*);
static bool enabled=false;
struct Events {u64 calls,n,ticks,counted,positive;};
struct Line {Events e;u64 outside,peak;u32 peakStep,hist[1025];};
struct Window {
    Line lines[2];u64 start,steps,gaps;
    u32 first,last;
};
struct State {
    Events pending[2];uintptr_t system;u32 step,rng;
    bool busy;Window sum;
};
static thread_local State state{};
static bool valid(){
    return crowd::sig(0x59773a,80,0xd87bf85e)&&crowd::sig(0x597aac,49,0xff7f8b7e)&&
        crowd::sig(0x11a7ee0,96,0x201b95ea)&&crowd::sig(0x5e0f20,368,0x42a4efa4)&&
        crowd::sig(0x1198fd0,17,0x71e5f6c2);
}
static inline void discard(State& s){
    for(unsigned i=0;i<2;i++){
        s.sum.lines[i].outside+=s.pending[i].calls;
        s.pending[i]={};
    }
    s.system=0;
}
template<unsigned K,class F>
static inline void run(F fn,u8* result,bool expected){
    auto& s=state;
    auto sys=get<u8*>(base,ant::systemPtr);
    if(s.busy||targets::window.active||!sys||!expected){
        ++s.sum.lines[K].outside;return fn();
    }
    const auto step=get<u32>(sys,0xce0);
    if(s.system&&(s.system!=uintptr_t(sys)||s.step!=step))discard(s);
    s.system=uintptr_t(sys);s.step=step;
    struct Leave {State& s;~Leave(){s.busy=false;}} leave{s};
    s.busy=true;
    auto& p=s.pending[K];
    if(ant::select(s.rng,15)){
        auto t=ant::clockTicks();fn();auto dt=ant::clockTicks()-t;
        ++p.n;p.ticks+=dt;
    }else fn();
    ++p.calls;
    if constexpr(!K){
        p.positive+=get<ptr>(result,0x18)!=nullptr;
        p.counted+=get<u32>(result,0x20);
    }else p.positive+=get<u32>(result,0xc)==0;
}
static void search(u8* registry,int team,u8* task){
    run<0>([&]{targets::Find(base+0x5e0f20)(registry,team,task);},
           task,task&&get<ptr>(task,0)==base+0x17d24c0);
}
static void query(u8* world,u8* out,u8* request){
    run<1>([&]{World(base+0x11a7ee0)(world,out,request);},out,out!=nullptr);
}
static bool install(){
    if(!valid())return false;
    Edit e[]={{findSite,5,(ptr)search},{worldSite,5,(ptr)query}};
    return enabled=commitEdits(e,2,valid);
}
static unsigned percentile(const Line& r,u64 rank){
    for(unsigned i=0;i<1024;i++){
        if(rank<=r.hist[i])return i;
        rank-=r.hist[i];
    }
    return 1024;
}
static __attribute__((noinline)) void report(Window& w,u64 now){
    auto error=GetLastError();auto csr=_mm_getcsr();
    LARGE_INTEGER hz;
    if(QueryPerformanceFrequency(&hz)&&hz.QuadPart>0){
        ProbeLog log;char line[640];
        for(int k=0;k<2;k++){
            auto& r=w.lines[k];
            snprintf(line,sizeof line,"INFANTRY_AIM tid=%lu up=%llu span=%llu hz=%llu kind=%d steps=%llu first=%lu last=%lu gaps=%llu calls=%llu outside=%llu peak=%llu peak_step=%lu p95=%u p99=%u over=%lu n=%llu ticks=%llu counted=%llu positive=%llu",
              GetCurrentThreadId(),now,now-w.start,u64(hz.QuadPart),k,w.steps,w.first,w.last,w.gaps,r.e.calls,r.outside,r.peak,r.peakStep,
              percentile(r,(w.steps*95+99)/100),percentile(r,(w.steps*99+99)/100),r.hist[1024],r.e.n,r.e.ticks,r.e.counted,r.e.positive);
            log.line(line);
        }
        w={};w.start=now;
    }
    _mm_setcsr(csr);SetLastError(error);
}
static void close(u32 step){
    if(!enabled)return;
    auto& s=state;
    if(s.busy)return;
    auto& w=s.sum;
    const u64 now=GetTickCount64();
    if(!w.start)w.start=now;
    if(s.system&&(s.system!=uintptr_t(targets::window.system)||s.step!=step||
       get<u8*>(base,ant::systemPtr)!=targets::window.system||
       get<u32>(targets::window.system,0xce0)!=step))discard(s);
    if(!w.steps)w.first=step;
    else w.gaps+=step!=w.last+1;
    ++w.steps;w.last=step;
    for(int k=0;k<2;k++){
        auto& p=s.pending[k];auto& r=w.lines[k];
        if(w.steps==1||p.calls>r.peak){r.peak=p.calls;r.peakStep=step;}
        ++r.hist[p.calls>=1024?1024:p.calls];
        r.e.calls+=p.calls;r.e.positive+=p.positive;r.e.counted+=p.counted;
        r.e.n+=p.n;r.e.ticks+=p.ticks;p={};
    }
    s.system=0;
    if(now-w.start>=5000)report(w,now);
}
}
