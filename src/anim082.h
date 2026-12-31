#pragma once
// Only the animation worker's quaternion materialization site. Retain the
// published record, per-bone flags, translation, scale, callbacks and join.
// The global math routine and all other callers remain untouched.
namespace anim082 {
using Convert=void(*)(float*,const float*);
constexpr u32 gate=0x1165cf8,site=0x1165d64,math=0x63f90;
// One MXCSR snapshot per native record. The pinned worker reserves a 0x98
// byte local frame. [caller rsp+0x28..0x2b] is unused after this point,
// outside the 32-byte argument area and below the live cookie at +0x50.
// At entry R15 is the animator, RBP is zero. Return with exactly the flags
// of the displaced comparison. E8's return address adds eight bytes here.
static __attribute__((naked,noinline)) void snapshot(){
    asm("stmxcsr 0x30(%rsp)\n\t"
        "cmpq %rbp,0xd0(%r15)\n\t"
        "ret");
}
static bool valid(){
    return crowd::sig(0x1165b40,1083,0xf3c10ee9)&&crowd::sig(site,5,0x1bc87a7f)&&
        crowd::sig(gate,7,0x5a3df388)&&
        crowd::sig(math,317,0xdd4aefef)&&crowd::sig(0x1c36994,4,0x1b587698);
}
#pragma GCC push_options
#pragma GCC target("avx,no-fma")
static inline __m128 sub(__m128 a,__m128 b){
    __m128 out;asm("vsubps %2,%1,%0":"=x"(out):"x"(a),"x"(b));return out;
}
// On Win64 slot six is [caller rsp+0x28]. Slots three through five are
// never observed. No code pointer, world state or actor data is cached.
template<bool Witness>static void rotate(float* out,const float* q,uintptr_t,uintptr_t,uintptr_t,u32 control){
    if((control&0x1f80u)!=0x1f80u)return Convert(base+math)(out,q);
    if constexpr(Witness)if(!animMeter::seen.load(std::memory_order_relaxed))
        animMeter::seen.store(true,std::memory_order_relaxed);
    const auto v=_mm_loadu_ps(q);
    // Duplicate an xyz computation in spare lanes. Never double w, multiply
    // a spare w by zero, change subtraction direction or fuse operations.
    const auto xyz=_mm_permute_ps(v,_MM_SHUFFLE(0,2,1,0));
    const auto two=plusV(xyz,xyz);
    const auto square=timesV(xyz,two);
    const auto d=sub(_mm_set1_ps(1.f),plusV(
        _mm_permute_ps(square,_MM_SHUFFLE(2,1,2,2)),
        _mm_permute_ps(square,_MM_SHUFFLE(1,0,0,1))));
    const auto cross=timesV(_mm_permute_ps(xyz,_MM_SHUFFLE(0,1,0,0)),
                           _mm_permute_ps(two,_MM_SHUFFLE(1,2,2,1)));
    const auto w=timesV(_mm_permute_ps(v,255),_mm_permute_ps(two,_MM_SHUFFLE(2,0,1,2)));
    const auto plus=plusV(w,cross),minus=sub(cross,w);
    const auto zero=_mm_setzero_ps();
    const auto row0=_mm_blend_ps(_mm_unpacklo_ps(d,plus),_mm_permute_ps(minus,85),4);
    const auto row1=_mm_blend_ps(_mm_blend_ps(minus,d,2),plus,4);
    const auto row2=_mm_blend_ps(_mm_unpackhi_ps(_mm_unpacklo_ps(plus,plus),minus),d,4);
    _mm_storeu_ps(out,_mm_blend_ps(row0,zero,8));
    _mm_storeu_ps(out+4,_mm_blend_ps(row1,zero,8));
    _mm_storeu_ps(out+8,_mm_blend_ps(row2,zero,8));
}
#pragma GCC pop_options
#include "anim_rows083.h"
static bool install(){
    if(!valid())return false;
    Edit edits[]={{gate,7,(ptr)snapshot},{site,5,animMeter::enabled?(ptr)rotate<true>:(ptr)rotate<false>}};
    if(rows::enabled)edits[0].handler=animMeter::enabled?(ptr)rows::entry<true>:(ptr)rows::entry<false>;
    return commitEdits(edits,2,valid);
}
}
