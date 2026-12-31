#pragma once
// Included inside anim082. Work stays within one currently claimed actor.
// The original producer, callback before materialization and final join stay
// native. Never inspect the next record or defer an output to another job.
namespace rows {

#pragma GCC push_options
#pragma GCC target("avx,no-fma")
// Scalar add matters here. Packed addition of discarded lanes can raise a
// different floating-point exception on the otherwise unused W component.
static inline __m128 sum1(__m128 a,__m128 b){
    __m128 x;asm("vaddss %2,%1,%0":"=x"(x):"x"(a),"x"(b));return x;
}
template<bool Normalize>
static inline void scale(float* dst,const float* amount){
    const __m128 v=_mm_loadu_ps(dst);
    __m128 factor;
    if constexpr(Normalize){
        const auto sq=timesV(v,v);
        const auto l=sum1(sum1(_mm_permute_ps(sq,85),sq),_mm_permute_ps(sq,170));
        const auto z=_mm_setzero_ps();
        // Unordered must proceed. A sum of three squares cannot be negative.
        if(_mm_movemask_ps(_mm_cmpeq_ss(l,z))&1)return;
        auto a=_mm_max_ss(_mm_load_ss(amount),z);
        const auto s=_mm_sqrt_ss(l);
        factor=_mm_permute_ps(_mm_div_ss(a,s),0);
    }else factor=_mm_broadcast_ss(amount);
    _mm_storeu_ps(dst,_mm_blend_ps(timesV(factor,v),v,8));
}
template<bool Normalize>
static inline void scales(float* dst,const u8* in){
    auto f=reinterpret_cast<const float*>(in+32);
    scale<Normalize>(dst,f);scale<Normalize>(dst+4,f+1);scale<Normalize>(dst+8,f+2);
}
// Return zero to take the existing empty-list branch AFTER all rows are
// ready. On rejection, return one before writing and resume the old loop.
template<bool Probe>
static __attribute__((noinline,used)) int apply(u8* owner,u8* channel,unsigned csr){
    u64 n=get<u64>(owner,0xd0);
    if(!n)return 0;
    if(n>4096||(csr&0x1f80u)!=0x1f80u)return 1;
    if constexpr(Probe)if(!animMeter::rowsSeen.load(std::memory_order_relaxed))
        animMeter::rowsSeen.store(true,std::memory_order_relaxed);
    for(u64 i=0;i<n;++i){
        const auto in=get<const u8*>(channel,8)+i*64;
        auto dst=get<float*>(get<const u8*>(owner,0xc0)+8*i,0);
        auto bits=in[48];
        if(bits&1){
            _mm_storeu_ps(dst+12,_mm_loadu_ps(reinterpret_cast<const float*>(in)));
            bits=in[48];
        }
        if(bits&2){
            if constexpr(Probe)if(!animMeter::seen.load(std::memory_order_relaxed))
                animMeter::seen.store(true,std::memory_order_relaxed);
            rotate<false>(dst,reinterpret_cast<const float*>(in+16),0,0,0,0x1f80);
            if(in[48]&4)scales<false>(dst,in);
        }else if(bits&4)scales<true>(dst,in);
        n=get<u64>(owner,0xd0);
    }
    return 0;
}
#pragma GCC pop_options
// Original worker keeps R15=owner, R13=channel, EBP=0 here. Use its reserved
// shadow space, write exactly the 082 MXCSR slot, and tail-enter a Win64
// function with an ordinary return. The two bytes after CALL are TEST EAX,EAX.
template<bool Probe>
static __attribute__((naked,noinline)) void entry(){
    asm volatile("stmxcsr 0x30(%%rsp)\n\t"
        "mov %%r15,%%rcx\n\tmov %%r13,%%rdx\n\tmov 0x30(%%rsp),%%r8d\n\t"
        "jmp %c0"::"i"(apply<Probe>));
}
}
