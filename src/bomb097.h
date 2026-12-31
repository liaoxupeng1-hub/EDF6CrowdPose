#pragma once
// E602 held bombs only. A blast has synchronous, recursively observable effects.
// Keep every native frame and the original return order. Move a deep subtree
// to an independent, temporary stack on THIS thread. Never enqueue a blast.
namespace bomb97 {
using Blast=void(*)(u8*);
using Limits=void(WINAPI*)(PULONG_PTR,PULONG_PTR);
constexpr u32 site=0x34a932, target=0x349fc0, table=0x17ad518;
constexpr u32 turn=64;
constexpr usize reserve=32u*1024*1024, commit=128u*1024, margin=384u*1024;
static Limits limits=nullptr;
static bool enabled=false;
static bool valid(){
    ptr hit=nullptr,apply=nullptr;
    return crowd::sig(0x34a680,0x486,0x079345f3)
        &&crowd::sig(target,0x4f2,0x06b62a5c)
        &&crowd::sig(0x542670,0x1e1,0xf55f52d3)
        &&crowd::sig(0x543920,0x372,0xc890a8dd)
        &&imageRange(table,0x98)
        &&read(base+table+0x90,&hit,8)&&hit==base+0x34a680
        &&read(base+table+0x48,&apply,8)&&apply==base+0x54a530;
}
struct Environment {
    DWORD error;
    unsigned mx;
    u16 x87;
    void save(){
        error=GetLastError();mx=_mm_getcsr();
        asm volatile("fnstcw %0":"=m"(x87));
    }
    void restore()const{
        asm volatile("fldcw %0"::"m"(x87));
        _mm_setcsr(mx);SetLastError(error);
    }
};
// The only pointer to a gameplay object on the second stack belongs to
// this synchronous invocation. The parent remains live until it returns.
struct Transfer {
    ptr parent;
    u8* object;
    Environment env;
};
struct Totals {u64 chains,calls,peak,moves,fail,foreign,ticks,worst;};
struct Local {
    Totals totals;
    ULONG_PTR low,high;
    u64 start;
    u32 depth,peak,moves;
    bool child,declined,foreign,announced;
};
static thread_local Local state{};
#ifdef FIXTURE
static thread_local int simulate=0;
#endif
static void WINAPI subtree(void* arg){
    auto& t=*static_cast<Transfer*>(arg);
    t.env.restore();
    Blast(base+target)(t.object);
    t.env.save();
    // The caller destroys this dormant fiber. Returning from a fiber entry
    // would instead terminate the invoking thread.
    for(;;)SwitchToFiber(t.parent);
}
static __attribute__((noinline)) void announce(const char* label,const Local& s){
    char b[190];
    snprintf(b,sizeof b,"BOMB_STACK tid=%lu up=%llu event=%s depth=%lu peak=%lu moves=%lu reserveKiB=%llu",
        GetCurrentThreadId(),GetTickCount64(),label,s.depth,s.peak,s.moves,u64(reserve/1024));
    logline(b);
}
static __attribute__((noinline)) void extend(Local& s,u8* object,const Environment& entry){
    Transfer t{nullptr,object,entry};
    ptr worker=nullptr;
#ifdef FIXTURE
    if(simulate!=1)
#endif
        worker=CreateFiberEx(commit,reserve,FIBER_FLAG_FLOAT_SWITCH,subtree,&t);
    if(worker){
#ifdef FIXTURE
        if(simulate!=2)
#endif
            t.parent=ConvertThreadToFiberEx(nullptr,FIBER_FLAG_FLOAT_SWITCH);
    }
    if(!worker||!t.parent){
        if(worker)DeleteFiber(worker);
        s.declined=true;
        if(logging){++s.totals.fail;announce("unavailable",s);}
        entry.restore();
        return Blast(base+target)(object);
    }
    s.child=true;++s.moves;
    if(logging&&!s.announced){s.announced=true;announce("begin",s);}
    SwitchToFiber(worker);
    // Native execution has completed exactly once. Never retry on a
    // teardown failure. Do not delete either a current or a foreign fiber.
    DeleteFiber(worker);
    const bool restored=ConvertFiberToThread()!=FALSE;
    s.child=false;
    if(!restored){
        s.declined=true;
        if(logging){++s.totals.fail;announce("restore_failed",s);}
    }
    t.env.restore();
}
static __attribute__((noinline)) void finish(Local& s){
    Environment end;end.save();
    const auto dt=frame94::clock()-s.start;
    auto& a=s.totals;
    ++a.chains;a.ticks+=dt;a.moves+=s.moves;a.foreign+=s.foreign;
    if(dt>a.worst)a.worst=dt;
    if(s.peak>a.peak)a.peak=s.peak;
    if(s.moves)announce("done",s);
    end.restore();
}
static void blast(u8* object){
    Environment entry;entry.save();
    auto& s=state;
    if(!s.depth){
        s.peak=s.moves=0;
        s.declined=s.foreign=IsThreadAFiber()!=FALSE;
        limits(&s.low,&s.high);
        if(logging)s.start=frame94::clock();
    }
    ++s.depth;
    watch99::Scope progress(watch99::blast,s.depth);
    if(logging){++s.totals.calls;if(s.depth>s.peak)s.peak=s.depth;}
    const auto sp=ULONG_PTR(&entry);
    const bool own=!s.declined&&!s.child&&sp>=s.low&&sp<s.high;
    if(own&&(s.depth>=turn||sp-s.low<margin)&&!IsThreadAFiber()){
        extend(s,object,entry);
    }else{
        entry.restore();
        Blast(base+target)(object);
    }
    --s.depth;
    if(!s.depth&&logging)finish(s);
}
static void report(ProbeLog& log,u64 up){
    if(!enabled||!logging)return;
    auto& a=state.totals;
    if(!a.calls||state.depth)return;
    char b[300];
    snprintf(b,sizeof b,"BOMB_CHAIN tid=%lu up=%llu chains=%llu calls=%llu peak=%llu moves=%llu failures=%llu foreign=%llu ticks=%llu worst=%llu",
        GetCurrentThreadId(),up,a.chains,a.calls,a.peak,a.moves,a.fail,a.foreign,a.ticks,a.worst);
    log.line(b);a={};
}
static bool install(){
    limits=reinterpret_cast<Limits>((ptr)GetProcAddress(GetModuleHandleW(L"kernel32.dll"),"GetCurrentThreadStackLimits"));
    if(!limits||!valid())return false;
    Edit patch{site,5,(ptr)blast};
    return enabled=commitEdits(&patch,1,valid);
}
}
