#pragma once
// Additional Test-only measurements. The original shared shape query,
// world virtual dispatch and all candidate and hit processing still run.
// No pointer or shape survives the sampled synchronous invocation.
namespace shotProfile {
using NewShape=u8*(*)(u8*,u8*,u8);
using Drop=void(*)(u8*);
struct Capture {
    u8* shape;
    u64 createTicks,ready,closing,dropTicks;
    unsigned phase;
    u8 *receiver;uintptr_t expect;
    u32 candidates,joined,objects,typed,shortcut;
    bool control;
    u32 nullNative,nullFast;
};
static thread_local Capture* active;
static std::atomic<unsigned> watching{};
static bool enabled=false,routes=false,typeCounters=false;
static bool valid(){
    return crowd::sig(0x11a70b0,976,0x721815e5)&&crowd::sig(0x11a713d,5,0x11248670)&&
           crowd::sig(0x11a7441,5,0x2afe38dc)&&crowd::sig(0xda0690,106,0x773080d2)&&
           crowd::sig(0x978fb0,34,0x0469a651)&&crowd::sig(0x11a73b2,6,0x063ab12d);
}
static u8* create(u8* output,u8* box,u8 flags){
    auto fn=NewShape(base+0xda0690);
    if(!watching.load(std::memory_order_relaxed))return fn(output,box,flags);
    // Light query trials share the ticket, never the extra inner clocks.
    auto* s=active;if(!s||s->receiver||s->phase)return fn(output,box,flags);
    s->phase=1;
    const auto a=ant::clockTicks();
    auto result=fn(output,box,flags);
    const auto t=ant::clockTicks();
    s->createTicks=t-a;s->ready=t;s->shape=get<u8*>(result,0);s->phase=2;
    return result;
}
static void release(u8* shape){
    auto fn=Drop(base+0x978fb0);
    if(!watching.load(std::memory_order_relaxed))return fn(shape);
    auto* s=active;
    if(!s||s->phase!=2||s->shape!=shape)return fn(shape);
    s->phase=3;s->closing=ant::clockTicks();
    fn(shape);
    s->dropTicks=ant::clockTicks()-s->closing;
    s->shape=nullptr;s->phase=4;
}
static bool install(){
    Edit sites[]={{0x11a713d,5,(ptr)create},{0x11a7441,5,(ptr)release}};
    if(!valid()||!commitEdits(sites,2,valid))return false;
    enabled=true;return true;
}
struct Route {
    u64 n,ticks,candidates,joined,objects,typed,shortcut,exact2,dropped,nullNative,nullFast;
};
struct Bin {
    Route route[2];
    u64 light,ticks,deep,deepTicks,created,middle,released,incomplete,ids;
};
struct Trace {
    Capture& s;
    explicit Trace(Capture& c):s(c){active=&s;watching.fetch_add(1,std::memory_order_relaxed);}
    ~Trace(){active=nullptr;watching.fetch_sub(1,std::memory_order_relaxed);}
};
static inline void add(Bin& r,const Capture& s,bool deep,u64 delta,u32 ids){
    r.ids+=ids;
    if(!deep){
        ++r.light;r.ticks+=delta;
        if(routes&&s.receiver){
            auto& a=r.route[!s.control];
            ++a.n;a.ticks+=delta;
            a.candidates+=s.candidates;a.joined+=s.joined;a.objects+=s.objects;
            a.typed+=s.typed;a.shortcut+=s.shortcut;a.exact2+=s.candidates==2;
            a.dropped+=s.candidates==0;
            a.nullNative+=s.nullNative;a.nullFast+=s.nullFast;
        }
        return;
    }
    if(s.phase!=4||s.closing<s.ready||s.createTicks+(s.closing-s.ready)+s.dropTicks>delta){
        ++r.incomplete;return;
    }
    ++r.deep;r.deepTicks+=delta;
    r.created+=s.createTicks;r.middle+=s.closing-s.ready;r.released+=s.dropTicks;
}
static void report(ProbeLog& log,const Bin& b,unsigned site,unsigned bin,u64 stamp,u64 hz){
    if(!b.light&&!b.deep&&!b.incomplete)return;
    char text[480];
    snprintf(text,sizeof text,"SHOT_BUCKET tid=%lu up=%llu hz=%llu site=%u bin=%u ids=%llu light=%llu ticks=%llu deep=%llu deep_ticks=%llu make=%llu middle=%llu drop=%llu incomplete=%llu",
         GetCurrentThreadId(),stamp,hz,site,bin,b.ids,b.light,b.ticks,b.deep,b.deepTicks,
         b.created,b.middle,b.released,b.incomplete);
    log.line(text);
    for(int i=0;i<2;++i){
        auto& v=b.route[i];if(!v.n)continue;
        snprintf(text,sizeof text,"SHOT_OWNER tid=%lu up=%llu hz=%llu site=%u bin=%u arm=%d n=%llu ticks=%llu incoming=%llu pairs=%llu objects=%llu typed=%llu exact=%llu dual=%llu none=%llu",
            GetCurrentThreadId(),stamp,hz,site,bin,i,v.n,v.ticks,v.candidates,v.joined,v.objects,v.typed,v.shortcut,v.exact2,v.dropped);
        log.line(text);
        if(typeCounters){
            snprintf(text,sizeof text,"SHOT_TYPE tid=%lu up=%llu hz=%llu site=%u bin=%u arm=%d n=%llu typed=%llu null_native=%llu null_fast=%llu",
                GetCurrentThreadId(),stamp,hz,site,bin,i,v.n,v.typed,v.nullNative,v.nullFast);
            log.line(text);
        }
    }
}
}
