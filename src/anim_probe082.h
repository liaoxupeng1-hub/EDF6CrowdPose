#pragma once
// Only the native animation producer, followed immediately by its own join.
// The native queue owns the records and all events. No worker submits, join
// elision or interpolation of animation events. Worker counts use their own
// sparse batches, separate from paired dispatcher timings.
namespace animMeter {
using crowd::Publish;
static Publish publish=nullptr;
static bool enabled=false;
static constexpr u32 producer=0x116f67e,joinSite=0x116f687;
static std::atomic<bool> seen{},rowsSeen{};
struct Frame {u8* pool;u64 n,threads,t0,t1;ranges::meter::Policy policy;bool tracked;};
struct Window {
    Frame frame;
    bool busy;
    u64 at,n,records,peak,dispatch,join,overall,largest,lo,hi,miss;
};
static thread_local Window stats{};
static void start(u8* pool,crowd::Job job,ptr records,int n){
    if(!enabled||!pool||job!=crowd::Job(base+ranges::anim)||n<=0||!records)
        return publish(pool,job,records,n);
    auto& t=stats;
    if(t.busy){
        // An inner publisher must not add records to the outer sample.
        auto saved=ranges::meter::policy;
        ranges::meter::policy=ranges::meter::Policy::normal;
        publish(pool,job,records,n);
        ranges::meter::policy=saved;
        return;
    }
    if(t.frame.pool){
        // If a join went missing, never reuse partially written share
        // counters. The native publisher remains entirely independent.
        ++t.miss;
        if(t.frame.policy==ranges::meter::Policy::share)++ranges::meter::counts(t.frame.n).missed;
    }
    t.busy=true;
    if(!t.at)t.at=GetTickCount64();
    const auto threads=get<u64>(pool,24);
    const bool tracked=ranges::meter::observable(n,threads);
    const auto pick=tracked?ranges::meter::choose(n,15):ranges::meter::Policy::normal;
    if(tracked)ranges::meter::policy=pick;
    t.frame={pool,u64(n),threads,ant::clockTicks(),0,pick,tracked};
    publish(pool,job,records,n);
    t.frame.t1=ant::clockTicks();
    if(tracked)ranges::meter::policy=ranges::meter::Policy::normal;
    t.busy=false;
}
static void report(Window& t,u64 now){
    const auto saved=GetLastError();const auto csr=_mm_getcsr();LARGE_INTEGER hz;
    if(QueryPerformanceFrequency(&hz)&&hz.QuadPart>0){
        char line[572];ProbeLog log;
        snprintf(line,sizeof line,"ANIM_BATCH tid=%lu up=%llu span=%llu hz=%llu batches=%llu records=%llu max_size=%llu pool_low=%llu pool_high=%llu dispatch=%llu join=%llu total=%llu longest=%llu missed=%llu quat_seen=%u rows_seen=%u",
             GetCurrentThreadId(),now,now-t.at,u64(hz.QuadPart),t.n,t.records,t.peak,t.lo,t.hi,t.dispatch,t.join,t.overall,
             t.largest,t.miss,unsigned(seen.load(std::memory_order_relaxed)),unsigned(rowsSeen.load(std::memory_order_relaxed)));
        log.line(line);if(ranges::meter::enabled)ranges::meter::output(log,now,hz.QuadPart);
        t={};t.at=now;
    }
    _mm_setcsr(csr);SetLastError(saved);
}
static void finish(u8* pool){
    auto fn=Sync(base+0x65f10);
    auto& t=stats;
    if(!enabled||!pool||t.busy||pool!=t.frame.pool)return fn(pool);
    t.busy=true;
    auto a=ant::clockTicks();
    fn(pool);
    auto b=ant::clockTicks();
    auto f=t.frame;t.frame={};
    const bool good=f.t0<=f.t1&&f.t1<=a&&a<=b;
    if(f.tracked)ranges::meter::complete(f.n,f.policy,b-f.t0,b-a,good);
    if(good){
        if(!t.n||f.threads<t.lo)t.lo=f.threads;
        if(f.threads>t.hi)t.hi=f.threads;
        if(f.n>t.peak)t.peak=f.n;
        ++t.n;t.records+=f.n;t.dispatch+=f.t1-f.t0;t.join+=b-a;
        auto d=b-f.t0;
        t.overall+=d;if(d>t.largest)t.largest=d;
    }else ++t.miss;
    auto now=GetTickCount64();
    if(now-t.at>=5000)report(t,now);
    t.busy=false;
}
static bool valid(){
    return crowd::sig(0x116f683,69,0x8d592e68)&&crowd::sig(joinSite,5,0x58186d3e)&&
        crowd::sig(0x65f10,97,0x993e7f9a);
}
static bool install(){
    if(!publish||!valid())return false;
    Edit join{joinSite,5,(ptr)finish};
    return enabled=commitEdits(&join,1,valid);
}
}
