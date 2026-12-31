#pragma once
// Two caller sites only. Do not replace the pool attachment, graph setup,
// solver or job callbacks. Elapsed time includes any waits in the call.
namespace phase92 {
constexpr u32 before=0x1199359,after=0x1199479,step=0x11ad780;
using Native=u64(*)(u8*,u8*,u8*,float);
struct Counts {u64 calls,ticks,peak,ge4,ge8,ge16,ge32,nested;};
struct Window {u64 start;Counts phase[2];unsigned active;};
static thread_local Window window{};
static u64 frequency,limits[4];

// Only the executing thread may identify its own outer phase. In particular
// a worker running concurrently on another thread gets no guessed owner.
[[maybe_unused]] static unsigned overlap(){
    const unsigned p=window.active;
    return p<=2?p:0;
}
struct Scope {
    Window& w;
    const unsigned previous;
    Scope(Window& s,unsigned p):w(s),previous(s.active){w.active=previous?3:p;}
    ~Scope(){w.active=previous;}
};
static void record(Counts& c,u64 ticks){
    ++c.calls;c.ticks+=ticks;
    if(c.peak<ticks)c.peak=ticks;
    c.ge4+=ticks>=limits[0];c.ge8+=ticks>=limits[1];
    c.ge16+=ticks>=limits[2];c.ge32+=ticks>=limits[3];
}
static __attribute__((noinline)) void report(Window& w,u64 now){
    ProbeLog log;
    char text[416];
    for(unsigned i=0;i<2;++i){
        auto& c=w.phase[i];
        if(!c.calls&&!c.nested)continue;
        snprintf(text,sizeof text,"PHYSICS_CLOCK tid=%lu up=%llu span=%llu hz=%llu phase=%u calls=%llu ticks=%llu peak=%llu ge4=%llu ge8=%llu ge16=%llu ge32=%llu nested=%llu",
                 GetCurrentThreadId(),now,now-w.start,frequency,i+1,c.calls,c.ticks,c.peak,c.ge4,c.ge8,c.ge16,c.ge32,c.nested);
        log.line(text);c={};
    }
    w.start=now;
}
// Windows x64: RCX, RDX, R8, XMM3 (scalar step). Neither caller consumes
// RAX but forward the native exit register, MXCSR and last error unchanged.
template<unsigned P> static u64 measure(u8* scene,u8* pool,u8* jobs,float delta){
    const auto incoming=GetLastError();
    const auto csr=_mm_getcsr();
    auto& w=window;
    auto& c=w.phase[P-1];
    Scope scope(w,P);
    const auto native=Native(base+step);
    if(scope.previous){
        ++c.nested;
        _mm_setcsr(csr);SetLastError(incoming);
        return native(scene,pool,jobs,delta);
    }
    if(!w.start)w.start=GetTickCount64();
    LARGE_INTEGER first{},last{};
    const bool tracked=frame94::enabled&&frame94::state.nesting==1&&frame94::state.f.inside;
    constexpr auto part=P==1?frame94::step99::physics:frame94::step99::finish;
    if(tracked)watch99::advance(unsigned(frame94::state.f.a.ends+1),P==1?watch99::pre:watch99::post);
    QueryPerformanceCounter(&first);
    if(tracked)frame94::step99::start(part,u64(first.QuadPart));
    _mm_setcsr(csr);SetLastError(incoming);
    const auto answer=native(scene,pool,jobs,delta);
    const auto result=GetLastError();
    const auto finalCsr=_mm_getcsr();
    QueryPerformanceCounter(&last);
    if(tracked){
        frame94::step99::end(part,u64(last.QuadPart));
        watch99::publish(P==1?watch99::system:watch99::lead);
    }
    frame94::phase(P,u64(first.QuadPart),u64(last.QuadPart));
    record(c,last.QuadPart>first.QuadPart?u64(last.QuadPart-first.QuadPart):0);
    const auto now=GetTickCount64();
    if(now-w.start>=5000){watch99::Scope note(watch99::report);report(w,now);}
    _mm_setcsr(finalCsr);SetLastError(result);
    return answer;
}
static bool valid(){
    // The signatures include both relative calls and all of the native
    // callee, but exclude the Havok, target and animation install sites.
    return crowd::sig(0x1199344,35,0x808c32dc)&&crowd::sig(0x1199460,37,0xbccac86a)&&
           crowd::sig(step,202,0xa291d884);
}
static bool install(){
    LARGE_INTEGER hz{};
    if(!logging||!valid()||!QueryPerformanceFrequency(&hz)||hz.QuadPart<=0||
       u64(hz.QuadPart)>(~u64(0)-999)/32)return false;
    frequency=u64(hz.QuadPart);
    for(unsigned i=0;i<4;++i)limits[i]=(frequency*(4u<<i)+999)/1000;
    Edit e[]={{before,5,(ptr)measure<1>},{after,5,(ptr)measure<2>}};
    return commitEdits(e,2,valid);
}
}
