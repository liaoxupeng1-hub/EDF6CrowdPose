#pragma once
// Uses the existing verified draw and synchronization sites. No changes to
// device state, upload count, ordering, visibility, or matrix ownership.
namespace pieceBatch {static bool routeProbe90=false;}
namespace palette081 {
struct Receipt90 {
    // Match the just-finished upload without following the skeleton after a callback.
    uintptr_t sk,ctx,poses;unsigned n;
};
static thread_local Receipt90 receipt90{};
static bool wide=false,stream=false,probe=false;
static bool canWide(){
    unsigned a,b,c,d;
    if(!support() || !__get_cpuid_count(7,0,&a,&b,&c,&d) || !(b&bit_AVX512F))return false;
    asm volatile("xgetbv":"=a"(a),"=d"(d):"c"(0));
    return (a&0xe6)==0xe6;
}
#pragma GCC push_options
#pragma GCC target("avx")
static __attribute__((noinline)) void copyLive(const u8* __restrict r,u8* __restrict dst,unsigned n){
    // Both stock bounds calls exit immediately with a clear dirty flag.
    // The native middle pass still publishes every current 4x4 matrix.
    for(unsigned i=0;i<n;++i){
        const auto* p=r+272*i+176;
        _mm256_storeu_si256((__m256i*)(dst+64*i),_mm256_loadu_si256((const __m256i*)p));
        _mm256_storeu_si256((__m256i*)(dst+64*i+32),_mm256_loadu_si256((const __m256i*)(p+32)));
    }
}
#pragma GCC pop_options
static inline bool copyOK(u8* sk,const u8* r,u8* dst,u64 n){
    return r && dst && n && n<=1024 && !((uintptr_t(r)|uintptr_t(dst))&15) &&
        separate(dst,n*64,r,n*272) && separate(sk,177,dst,n*64) && separate(sk,177,r,n*272);
}
#pragma GCC push_options
#pragma GCC target("avx512f")
static inline __m512 mul16(__m512 a,__m512 b){
    __m512 x;asm("vmulps %2,%1,%0":"=v"(x):"v"(a),"v"(b));return x;
}
static inline __m512 add16(__m512 a,__m512 b){
    __m512 x;asm("vaddps %2,%1,%0":"=v"(x):"v"(a),"v"(b));return x;
}
static __attribute__((noinline)) void pack16(const u8* r,const float* pose,float* out,unsigned n){
    // Load each binding once. All four rows share each broadcast. The final
    // sum is operand-sensitive for NaNs. Only XYZ is sent to the uploader.
    const __m512i order=_mm512_setr_epi32(0,4,8,12, 1,5,9,13, 2,6,10,14, 3,7,11,15);
    for(unsigned i=0;i<n;++i,r+=272,pose+=16,out+=12){
        const auto m=_mm512_loadu_ps(r+48);
        const auto x=mul16(_mm512_maskz_permute_ps(0xffff,m,0),_mm512_maskz_broadcast_f32x4(0xffff,_mm_loadu_ps(pose)));
        const auto y=mul16(_mm512_maskz_permute_ps(0xffff,m,85),_mm512_maskz_broadcast_f32x4(0xffff,_mm_loadu_ps(pose+4)));
        const auto z=mul16(_mm512_maskz_permute_ps(0xffff,m,170),_mm512_maskz_broadcast_f32x4(0xffff,_mm_loadu_ps(pose+8)));
        const auto w=mul16(_mm512_maskz_permute_ps(0xffff,m,255),_mm512_maskz_broadcast_f32x4(0xffff,_mm_loadu_ps(pose+12)));
        const auto xy=add16(y,x),zw=add16(w,z);
        const auto sum=_mm512_mask_blend_ps(15,add16(zw,xy),add16(xy,zw));
        _mm512_mask_storeu_ps(out,0xfff,_mm512_maskz_permutexvar_ps(0xffff,order,sum));
    }
}
#pragma GCC pop_options
// Diagnostics only. An address is just a candidate identity within one
// mode-0 resolve, never dereferenced later. Only exact copies are compared.
// No prior draw's output is consumed by the renderer.
struct Witness {
    uintptr_t tag;unsigned n,control;
    u8 bind[96*64],pose[96*64];
};
struct Timing{u64 draws,bones,pack,upload;};
struct Stats{
    u64 at,calls,bones,mainCalls,clean,tracked,again,equal,large;
    Timing arms[2];
};
struct Watch{
    Stats s;unsigned seed,frame;bool main,busy;
    Witness slots[4];
};
static thread_local Watch watch{};
static inline u64 clock(){
    LARGE_INTEGER q;QueryPerformanceCounter(&q);return u64(q.QuadPart);
}
#include "draw082.h"
static inline bool scope(bool enter){
    if(!probe)return false;
    receipt90={};
    auto& a=watch;bool prev=a.main;
    if(enter){
        ++a.frame;
        for(auto& x:a.slots)x.tag=0;
    }
    a.main=enter;return prev;
}
static inline void restore(bool state){if(probe){watch.main=state;receipt90={};}}
static void trace(Watch& a,const u8* sk,const u8* r,const float* p,unsigned n){
    if(!a.main)return;
    ++a.s.mainCalls;
    if(n>96){++a.s.large;return;}
    const auto tag=uintptr_t(sk);
    unsigned hash=unsigned(tag>>4)*0x9e3779b1u+a.frame*0x85ebca6bu;
    hash^=hash>>16;
    if(hash&127)return;
    auto& slot=a.slots[(hash>>7)&3];
    unsigned control=_mm_getcsr()&0xffc0;
    if(slot.tag==tag && slot.n==n){
        ++a.s.again;
        bool ok=slot.control==control&&!memcmp(slot.pose,p,64*n);
        for(unsigned i=0;ok&&i<n;++i)ok=!memcmp(slot.bind+64*i,r+272*i+48,64);
        if(ok){++a.s.equal;return;}
    }
    ++a.s.tracked;
    slot.tag=tag;slot.n=n;slot.control=control;
    memcpy(slot.pose,p,64*n);
    for(unsigned i=0;i<n;++i)memcpy(slot.bind+64*i,r+272*i+48,64);
}
static void report(Stats& a,u64 stamp){
    LARGE_INTEGER hz;if(!QueryPerformanceFrequency(&hz)||hz.QuadPart<=0)return;
    const auto& x=a.arms[0];const auto& y=a.arms[1];
    char line[600];
    std::snprintf(line,sizeof line,
       "PALETTE tid=%lu up=%llu span=%llu hz=%llu calls=%llu bones=%llu main=%llu clean=%llu tracked=%llu repeated=%llu exact=%llu large=%llu std_n=%llu std_b=%llu std_pack=%llu std_upload=%llu wide_n=%llu wide_b=%llu wide_pack=%llu wide_upload=%llu",
       GetCurrentThreadId(),stamp,stamp-a.at,u64(hz.QuadPart),a.calls,a.bones,a.mainCalls,a.clean,
       a.tracked,a.again,a.equal,a.large,x.draws,x.bones,x.pack,x.upload,y.draws,y.bones,y.pack,y.upload);
    a={};a.at=stamp;ProbeLog log;log.line(line);small::report(log,stamp,u64(hz.QuadPart));
}
static __attribute__((noinline)) void submit(u8* sk,void* ctx,const u8* r,const float* p,unsigned n,bool use,Timing* time){
    // UpdateSubresource uses the resource size, not an explicit byte range.
    // Retain the full native 48 KiB backing even for short skeletons.
    alignas(64) float out[12288];
    const auto start=time?clock():0;
    if(use)pack16(r,p,out,n);
    else skin(r,p,out,n);
    const auto end=time?clock():0;
    Upload(base+0x113f860)(sk+72,ctx,out);
    if(time){
        auto done=clock();
        ++time->draws;time->bones+=n;time->pack+=end-start;time->upload+=done-end;
    }
}
static inline void render(u8* sk,void* ctx,const u8* r,const float* p,unsigned n,bool use,Timing* time){
    submit(sk,ctx,r,p,n,use,time);
}
static void measure(u8* sk,void* ctx,const u8* r,const float* p,unsigned n,unsigned route=0,const u8* poses=nullptr){
    auto& a=watch;
    if(a.busy)return render(sk,ctx,r,p,n,wide&&n>=16,nullptr);
    a.busy=true;
    auto& s=a.s;
    if(!s.at)s.at=GetTickCount64();
    ++s.calls;s.bones+=n;
    trace(a,sk,r,p,n);
    a.seed=a.seed*1664525u+1013904223u;
    unsigned arm=a.seed>>24;
    bool use=wide&&n>=16&&arm!=0;
    auto* t=(arm<2&&n>=16)?&s.arms[use]:nullptr;
    auto& meters=small::meters;small::count(meters,a.main,n,route);
    if(n<16)small::sample(meters,sk,ctx,r,p,n,arm);else render(sk,ctx,r,p,n,use,t);
    if(!(s.calls&255u)){
        u64 now=GetTickCount64();
        if(now-s.at>=5000){
            auto last=GetLastError();auto csr=_mm_getcsr();
            report(s,now);_mm_setcsr(csr);SetLastError(last);
        }
    }
    a.busy=false;
    if(!route&&poses&&pieceBatch::routeProbe90)
        receipt90={uintptr_t(sk),uintptr_t(ctx),uintptr_t(poses),n};
}
}

