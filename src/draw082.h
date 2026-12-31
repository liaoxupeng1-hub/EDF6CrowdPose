#pragma once
// Included in namespace palette081. A scratch store, never a result cache.
// One complete allocation per participating thread. The driver consumes all
// source data during UpdateSubresource. A nested call uses the private stack.
namespace small {
static bool enabled=false;
static constexpr unsigned limit=12;
static inline unsigned category(unsigned n){
    return n==1?0:n==2?1:n<=4?2:n<=8?3:n<=12?4:n<16?5:n<32?6:n<=96?7:8;
}
struct alignas(64) Work {float out[12288];bool inUse;};
static thread_local Work scratch{};
static __attribute__((noinline)) void upload(u8* sk,void* ctx,const u8* r,const float* p,unsigned n){
    auto& a=scratch;
    if(a.inUse)return ::pack(sk,ctx,r,p,n);
    a.inUse=true;
    struct Done {Work& w;~Done(){w.inUse=false;}} done{a};
    skin(r,p,a.out,n);
    Upload(base+0x113f860)(sk+72,ctx,a.out);
}
struct Arm {u64 requests,ticks;};
struct Short {
    u64 main,other,shortCalls,longCalls,bySize[9],route[3],mainRoute[3];
    Arm timing[6][2];
};
static thread_local Short meters{};
static inline void count(Short& s,bool main,unsigned n,unsigned route){
    ++s.route[route];if(main){++s.main;++s.mainRoute[route];}else ++s.other;
    ++s.bySize[category(n)];
    if(n<=limit)++s.shortCalls;else ++s.longCalls;
}
static void sample(Short& s,u8* sk,void* ctx,const u8* r,const float* p,unsigned n,unsigned arm){
    bool use=enabled&&n<=limit&&arm!=0;
    auto t=arm<2?clock():0;
    if(use)upload(sk,ctx,r,p,n);else ::pack(sk,ctx,r,p,n);
    if(arm<2){
        auto delta=clock()-t;
        auto& timing=s.timing[category(n)][use];
        ++timing.requests;timing.ticks+=delta;
    }
}
static void report(ProbeLog& log,u64 stamp,u64 hz){
    char line[608];auto& t=meters;auto tid=GetCurrentThreadId();
    snprintf(line,sizeof line,"DRAW_SIZE tid=%lu up=%llu hz=%llu main=%llu other=%llu eligible=%llu larger=%llu bins=%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu routes=%llu,%llu,%llu main_routes=%llu,%llu,%llu",
        tid,stamp,hz,t.main,t.other,t.shortCalls,t.longCalls,t.bySize[0],t.bySize[1],t.bySize[2],
        t.bySize[3],t.bySize[4],t.bySize[5],t.bySize[6],t.bySize[7],t.bySize[8],t.route[0],t.route[1],t.route[2],
        t.mainRoute[0],t.mainRoute[1],t.mainRoute[2]);
    log.line(line);
    for(int i=0;i<6;i++){
        const auto& a=t.timing[i][0];const auto& b=t.timing[i][1];
        if(!a.requests&&!b.requests)continue;
        snprintf(line,sizeof line,"DRAW_SHORT tid=%lu up=%llu hz=%llu bin=%d old=%llu,%llu scratch=%llu,%llu",
            tid,stamp,hz,i,a.requests,a.ticks,b.requests,b.ticks);
        log.line(line);
    }
    t={};
}
// This stream must not depend on a PALETTE flush from the copy thread.
struct Copies { u64 at,attempts,fast,bones; };
static thread_local Copies copies{};
static void sync(bool fast,u64 n){
    auto& s=copies;
    if(!s.at)s.at=GetTickCount64();
    ++s.attempts;
    if(fast){++s.fast;s.bones+=n;}
    if((s.attempts&255u)!=0)return;
    auto now=GetTickCount64();if(now-s.at<5000)return;
    const auto saved=GetLastError();const auto csr=_mm_getcsr();
    char line[256];
    snprintf(line,sizeof line,"POSE_SYNC tid=%lu up=%llu span=%llu calls=%llu clean=%llu clean_bones=%llu",
        GetCurrentThreadId(),now,now-s.at,s.attempts,s.fast,s.bones);
    s={now,0,0,0};
    { ProbeLog log;log.line(line); }
    _mm_setcsr(csr);SetLastError(saved);
}
}
