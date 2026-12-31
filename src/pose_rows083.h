#pragma once
// Included inside enemyPose. All four local rows of a single live bone can
// use the same four parent broadcasts. An intervening child is never skipped.
// Inputs and outputs in this layout are disjoint. Parent slots are immutable
// until the next write by the forward loop. No sharing across actors.
static bool whole=false;
static std::atomic<bool> wholeSeen{};
#pragma GCC push_options
#pragma GCC target("avx512f,no-fma")
static inline __m512 product(__m512 a,__m512 b){
    __m512 v;asm("vmulps %2,%1,%0":"=v"(v):"v"(a),"v"(b));return v;
}
static inline __m512 addRows(__m512 a,__m512 b){
    __m512 v;asm("vaddps %2,%1,%0":"=v"(v):"v"(a),"v"(b));return v;
}
static __attribute__((noinline)) void solve(u8* arr,int first,int stop){
    const u8 *last=nullptr,*owner=nullptr;
    __m512 x{},y{},z{},w{},prev{};
    const u8* const end=arr+272*stop;
    for(u8* r=arr+272*first;r!=end;r+=272){
        if(r[8]!=1)continue;
        const auto up=arr+272*get<u32>(r,16);
        if(last==up){
            x=_mm512_maskz_shuffle_f32x4(0xffff,prev,prev,0);
            y=_mm512_maskz_shuffle_f32x4(0xffff,prev,prev,85);
            z=_mm512_maskz_shuffle_f32x4(0xffff,prev,prev,170);
            w=_mm512_maskz_shuffle_f32x4(0xffff,prev,prev,255);
            owner=up;
        }else if(owner!=up){
            auto parent=reinterpret_cast<const float*>(up+176);
            x=_mm512_maskz_broadcast_f32x4(0xffff,_mm_loadu_ps(parent));
            y=_mm512_maskz_broadcast_f32x4(0xffff,_mm_loadu_ps(parent+4));
            z=_mm512_maskz_broadcast_f32x4(0xffff,_mm_loadu_ps(parent+8));
            w=_mm512_maskz_broadcast_f32x4(0xffff,_mm_loadu_ps(parent+12));
            owner=up;
        }
#ifdef FIXTURE
        else ++reused;
        ++visits;
#endif
        const auto a=_mm512_loadu_ps(r+112);
        const auto xy=addRows(product(_mm512_maskz_permute_ps(0xffff,a,0),x),
                              product(_mm512_maskz_permute_ps(0xffff,a,85),y));
        const auto xyz=addRows(xy,product(_mm512_maskz_permute_ps(0xffff,a,170),z));
        prev=addRows(xyz,product(_mm512_maskz_permute_ps(0xffff,a,255),w));
        _mm512_storeu_ps(r+176,prev);
        last=r;
        if(r==owner)owner=nullptr;
    }
}
#pragma GCC pop_options
