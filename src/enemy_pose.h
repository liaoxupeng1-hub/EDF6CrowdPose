#pragma once
// Only selected callers of 1100B90: the insect root and two humanoid paths.
// Read the live parent when it changes, never reuse across objects or frames.
namespace enemyPose {
using Fn=void(*)(u8*,const u8*);
constexpr u32 sites[]={0x4a9850,0x496c88,0x49952a};
static bool valid(){
    using crowd::sig;
    return sig(0x4a9846,21,0x7f3c9612)&&sig(0x496c7c,17,0xaf15e9f9)&&
           sig(0x499520,15,0x2c2e43e1)&&sig(0x1100b90,61,0x2aa6258e)&&
           sig(0x1100010,473,0x5853b865);
}
#ifdef FIXTURE
static thread_local u64 visits=0,reused=0;
#endif
#include "pose_rows083.h"
#include "pose_probe083.h"
#pragma GCC push_options
#pragma GCC target("avx,no-fma")
static inline __m256 pair(__m256 rows,__m256 x,__m256 y,__m256 z,__m256 w){
    auto xy=plusV(timesV(_mm256_permute_ps(rows,0),x),timesV(_mm256_permute_ps(rows,85),y));
    return plusV(plusV(xy,timesV(_mm256_permute_ps(rows,170),z)),
                 timesV(_mm256_permute_ps(rows,255),w));
}
static __attribute__((noinline)) void solvePairs(u8* arr,int first,int stop){
    const u8* cached=nullptr;
    __m256 x{},y{},z{},w{},prevA{},prevB{};
    const u8* prev=nullptr;
    auto end=arr+stop*272;
    for(auto r=arr+first*272;r!=end;r+=272){
        if(r[8]!=1)continue;
        auto parent=arr+intptr_t(get<int>(r,16))*272;
        if(parent==prev){
            x=_mm256_permute2f128_ps(prevA,prevA,0);
            y=_mm256_permute2f128_ps(prevA,prevA,17);
            z=_mm256_permute2f128_ps(prevB,prevB,0);
            w=_mm256_permute2f128_ps(prevB,prevB,17);
            cached=parent;
        }else if(parent!=cached){
            const auto m=reinterpret_cast<const __m128*>(parent+176);
            x=_mm256_broadcast_ps(m);y=_mm256_broadcast_ps(m+1);
            z=_mm256_broadcast_ps(m+2);w=_mm256_broadcast_ps(m+3);
            cached=parent;
        }
#ifdef FIXTURE
        else ++reused;
        ++visits;
#endif
        auto m=reinterpret_cast<const float*>(r+112);
        auto a=pair(_mm256_loadu_ps(m),x,y,z,w);
        auto b=pair(_mm256_loadu_ps(m+8),x,y,z,w);
        _mm256_storeu_ps(reinterpret_cast<float*>(r+176),a);
        _mm256_storeu_ps(reinterpret_cast<float*>(r+208),b);
        prev=r;prevA=a;prevB=b;
        if(r==cached)cached=nullptr;
    }
}
static void update(u8* sk,const u8* root){
    auto native=Fn(base+0x1100b90);
    auto arr=get<u8*>(sk,16);
    u64 n=get<u64>(sk,32);
    if(!arr || !root || n<2 || n>1024 || (uintptr_t(arr)&15) || (uintptr_t(root)&15) ||
       !separate(sk,177,arr,n*272) ||
       (root!=arr+176 && !separate(root,64,arr,n*272)) ||
       (_mm_getcsr()&0x1f80)!=0x1f80)return native(sk,root);
    int first=get<int>(arr,20),stop=get<int>(arr,32);
    if(stop==-1)stop=int(n);
    if(first<1 || first>=stop || stop>int(n))return native(sk,root);
    // Fail before writing anything on an unfamiliar parent layout.
    for(int k=first;k<stop;k++){
        const auto r=arr+272*k;
        if(r[8]==1&&get<u32>(r,16)>=n)return native(sk,root);
    }
    // Keep the original ascending dependency order, including inactive holes.
    sk[176]=1;
    if(root!=arr+176)memcpy(arr+176,root,64);
    rowsProbe::Timed* measured=nullptr;
    bool all=whole&&stop-first>=12;
    if(all){
        // A pure parent chain is latency-limited. Use three already validated
        // links to select a kernel, never to infer any transform or activity.
        auto sequential=[&](int i){
            auto r=arr+272*i;
            return r[8]==1&&get<int>(r,16)==i-1;
        };
        if(sequential(first+1)&&sequential((first+stop)/2)&&sequential(stop-1))all=false;
    }
    if(all&&rowsProbe::enabled)all=rowsProbe::selected(stop-first,measured);
    auto a=measured?ant::clockTicks():0;
    if(all)solve(arr,first,stop);
    else solvePairs(arr,first,stop);
    if(measured){measured->ticks+=ant::clockTicks()-a;++measured->n;measured->rows+=stop-first;}
    if(all&&logging&&!wholeSeen.load(std::memory_order_relaxed)&&!wholeSeen.exchange(true,std::memory_order_relaxed))
        logline("USED EnemyRows width=",u32(stop-first),true);
    if(logging)usage::once(usage::pose,u32(n));
}
#pragma GCC pop_options
}
