#pragma once
// Included inside actorProbe::berserk87 after Scope and Audit. The enclosing
// code owns all game writes. We only touch one private Batch<64>, never a
// previous actor's data, a cached result, or any native world queue.
namespace rows98 {
static bool enabled=false,wide=false,clock=false;
static bool supported(){
    unsigned a,b,c,d;
    // Gate the 16-wide implementation separately from generic ProxyRows16.
    return proxy::matrix95::family()&&palette081::canWide()&&
        __get_cpuid_count(7,0,&a,&b,&c,&d)&&(b&bit_AVX512DQ);
}
using Batch=proxy::Batch<64>;
static_assert(sizeof(proxy::Matrix)==64);
struct Range {
    uintptr_t lo,hi;
    Batch& work;
    Audit& audit;
    inline bool clear(const void* v,size_t n)const{
        const auto p=uintptr_t(v);
        return foot86::range(p,n)&&(p>=hi||p+n<=lo||
            audit.gap.accept(p,p+n,work.nodes,audit.active));
    }
};
// Mask out sign and mantissa first. This turns even sNaN inputs into +Inf
// without an FP exception and both subnormal signs into +0, just like the
// integer exponent check. Do not compare the original floats with FLT_MAX.
#pragma GCC push_options
#pragma GCC target("avx,no-fma")
struct Eight {
    static inline __m256 exps(const float* a){
        const auto exp=_mm256_set1_ps(__builtin_inff());
        return _mm256_max_ps(_mm256_and_ps(_mm256_loadu_ps(a),exp),
                             _mm256_and_ps(_mm256_loadu_ps(a+8),exp));
    }
    static inline bool finite(__m256 a){
        return !_mm256_movemask_ps(_mm256_cmp_ps(a,_mm256_set1_ps(__builtin_inff()),_CMP_EQ_OQ));
    }
    static inline bool pair(const float* a,const float* b){
        return finite(_mm256_max_ps(exps(a),exps(b)));
    }
    static inline bool outputs(const proxy::Matrix* m,int n){
        auto hi=_mm256_setzero_ps();
        for(int j=0;j<n;++j)hi=_mm256_max_ps(hi,exps(m[j].v));
        return finite(hi);
    }
    static inline bool run(proxy::Input* in,proxy::Matrix* m,int n){
        while(n>=16){
            for(int j=0;j<16;++j)proxy::compose(in[j],m[j]);
            if(!proxy::pack::pair(m))return false;
            in+=16;m+=16;n-=16;
        }
        if(n>=8){
            for(int j=0;j<8;++j)proxy::compose(in[j],m[j]);
            if(!proxy::eight::normalize8(m))return false;
            in+=8;m+=8;n-=8;
        }
        return !n||proxy::compute(in,m,n);
    }
};
#pragma GCC pop_options
#pragma GCC push_options
#pragma GCC target("avx512f,avx512dq,no-fma")
struct Sixteen {
    static inline unsigned special(const float* a){
        // Bits 0, 3, 4, 7 match quiet NaN, +Inf, -Inf and signaling NaN.
        return unsigned(_mm512_fpclass_ps_mask(_mm512_loadu_ps(a),0x99));
    }
    static inline bool pair(const float* a,const float* b){return !(special(a)|special(b));}
    static inline bool outputs(const proxy::Matrix* m,int n){
        unsigned bad=0;
        for(int j=0;j<n;++j)bad|=special(m[j].v);
        return !bad;
    }
    static inline bool run(proxy::Input* in,proxy::Matrix* m,int n){
        while(n>=16){
            if(!proxy::matrix95::full(in,m))return false;
            in+=16;m+=16;n-=16;
        }
        // Each block starts on an index divisible by 16, 64 slots maximum.
        // Only duplicate a validated lane. Writes never use padded entries.
        if(n>=9){
            for(int i=n;i<16;++i)in[i]=in[n-1];
            return proxy::matrix95::full(in,m);
        }
        return !n||Eight::run(in,m,n);
    }
};
#pragma GCC pop_options
struct Four {
    static inline bool pair(const float* a,const float* b){
        return foot86::finite64(a)&&foot86::finite64(b);
    }
    static inline bool outputs(const proxy::Matrix* m,int n){
        for(int i=0;i<n;++i)if(!foot86::finite64(m[i].v))return false;
        return true;
    }
    static inline bool run(proxy::Input* in,proxy::Matrix* m,int n){return proxy::compute(in,m,n);}
};
// Exactly one alias/range policy for all paths. Never prefetch a destination
// before validation or touch the next source after the first admission fault.
template<class Kernel>
static __attribute__((always_inline)) inline Result readAndCompute(u8* c,const Range& r){
    auto& w=r.work;
    const auto n=r.audit.active;
    for(int i=0;i<n;i++){
        auto& e=w.inputs[i];const auto b=(const u8*)e.local;
        if(!r.clear(b,72))return Result::layout;
        auto link=get<u8*>(b,64);
        if(!r.clear(link,8))return Result::layout;
        auto bone=get<u8*>(link,0);
        if(!r.clear(bone,240))return Result::layout;
        e.world=(const float*)(bone+176);
        if(!Kernel::pair(e.local,e.world))return Result::numeric;
    }
    if(!get<u8*>(c,0xc0))return Result::layout;
    if(!Kernel::run(w.inputs,w.results,n)||!Kernel::outputs(w.results,n))return Result::numeric;
    return Result::ok;
}
static __attribute__((target("avx,no-fma"),noinline)) Result narrow(u8* c,const Range& r){
    return readAndCompute<Eight>(c,r);
}
static __attribute__((target("avx512f,avx512dq,no-fma"),noinline)) Result broad(u8* c,const Range& r){
    return readAndCompute<Sixteen>(c,r);
}
// Combat only, per reporting thread. Count all eligible scoped attempts.
// On 1/256 execute the original 0.9.7 kernel; on a disjoint 1/256 time
// the selected implementation. Both include native fallback and callbacks.
// The older BerserkerProbe owns separate control arms, so never mix them.
#include "actor099.h"
struct Band {
    u64 count,ticks,accepted,parts;
};
struct Count {
    u64 calls,fast8,fast16,old,parts,mixed,shape,other;
    Band arm[2]; Breakdown cost;
};
struct Meter98 {Count row[derived][4];u32 seed;};
static thread_local Meter98 meter98{};
struct Sample {
    unsigned arm=2;
    Count* dest=nullptr;
    u64 start=0;
    Stamp* stage=nullptr;
    inline void begin(unsigned who,u64 n){
        auto& m=meter98;
        auto& v=m.seed;
        if(!v)v=(GetCurrentThreadId()^0xc5096813u)|1u;
        v^=v<<13;v^=v>>17;v^=v<<5;
        dest=&m.row[who][n==45?0:n==47?1:n==49?2:3];
        if(!(v&127u)){arm=(v>>7)&1u;start=ant::clockTicks();}
    }
    inline void end(const Audit& a,Result result){
        if(!dest)return;
        auto& c=*dest;
        if(arm<2){
            const auto stop=ant::clockTicks();
            auto& e=c.arm[arm];e.ticks+=stop-start;++e.count;
            if(stage)c.cost.arm[arm].add(*stage,a,result,start,stop);
            if(result==Result::ok){++e.accepted;e.parts+=a.active;}
        }
        ++c.calls;
        if(result==Result::ok){
            c.parts+=a.active;
            if(a.width==16)++c.fast16;else if(a.width==8)++c.fast8;else ++c.old;
        }else if(result==Result::mixed)++c.mixed;
        else if(result==Result::shape)++c.shape;
        else ++c.other;
        if(details&&result!=Result::ok)c.cost.count(a,result);
    }
};
[[maybe_unused]] static void report(ProbeLog& log,u64 up){
    if(!clock||probe||!enabled||!optimize||!logging)return;
    for(unsigned i=0;i<derived;i++)for(unsigned j=0;j<4;j++){
        auto& r=meter98.row[i][j];if(!r.calls)continue;
        const Band& a=r.arm[0];const Band& b=r.arm[1];
        char line[768];
        snprintf(line,sizeof line,"BERSERK_ROWS tid=%lu up=%llu table=%lu slots=%u calls=%llu ok8=%llu ok16=%llu ok4=%llu parts=%llu mixed=%llu shape=%llu other=%llu old=%llu old_ticks=%llu old_ok=%llu old_parts=%llu trial=%llu trial_ticks=%llu trial_ok=%llu trial_parts=%llu",
            GetCurrentThreadId(),up,roots[i].table,j==3?0u:45u+2u*j,r.calls,r.fast8,r.fast16,r.old,r.parts,
            r.mixed,r.shape,r.other,a.count,a.ticks,a.accepted,a.parts,b.count,b.ticks,b.accepted,b.parts);
        log.line(line);
        if(details)r.cost.emit(log,up,roots[i].table,j==3?0u:45u+2u*j);
        r={};
    }
}
}
