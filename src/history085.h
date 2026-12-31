#pragma once
// Only two calls to the angular predicate, not the 481F40 reference check.
// The creation path uses a 64-byte temporary. Periodic rechecks use a separate
// stack matrix. Neither has the candidate visitor's table fields at m-16/m+48.
namespace history085 {
constexpr u32 create=0x482340,review=0x4846c0;
struct Site { u64 calls,native,originalTicks,nativeYes,fast,fastTicks,fastYes,fallback; };
struct Meter { Site slots[2]; u32 rng; };
static thread_local Meter local{};
static bool optimize=false,observe=false;
static bool valid(){
    // Full creation branch and the history iteration (not the independent
    // HumanTarget edits in 481A40 and 48441D). Match shared predicate inputs.
    return crowd::sig(0x482190,618,0x3755be63)&&crowd::sig(0x48464f,199,0x046fdf2a)&&
           crowd::sig(0x484310,90,0xfa4627dc)&&crowd::sig(0x6bb5a0,40,0x6d9f302e)&&
           crowd::sig(0x481860,477,0x31a3e1ab)&&crowd::sig(0x4e100,227,0xae884270)&&
           crowd::sig(0x1c369d4,4,0x2d813a56)&&crowd::sig(0x1c369c4,4,0xaebf3856)&&
           crowd::sig(0x1c369c0,4,0xad8203d6)&&crowd::sig(0x1c36a90,4,0x6316d931);
}
template<bool Count>
static inline u8 angle(u8* obj,u8* matrix,float a,float b,Site* stats){
    // Same operation order and angle builder as the verified visitor. Never
    // reuse a result from a previous scan, iteration or a different target.
    if((_mm_getcsr()&0x1f80)==0x1f80&&
       get<u64>(base,0x481860)==0x00e8ec8148c48b48ULL&&
       get<u64>(base,0x4e100)==0x83485708245c8948ULL){
        int r=target084::angle(obj,matrix,a,b);
        if(r>=0)return u8(r);
    }
    if constexpr(Count)++stats->fallback;
    return target084::CheckAngle(base+0x481860)(obj,matrix,a,b);
}
static u8 execute(u8* obj,u8* matrix,float a,float b){
    return angle<false>(obj,matrix,a,b,nullptr);
}
template<int I>static u8 probe(u8* obj,u8* matrix,float a,float b){
    auto& s=local.slots[I];++s.calls;
    auto& x=local.rng;
    if(!x)x=(0x359b23adu^GetCurrentThreadId())|1u;
    x^=x<<13;x^=x>>17;x^=x<<5;
    auto original=target084::CheckAngle(base+0x481860);
    if(x&63u)return optimize?execute(obj,matrix,a,b):original(obj,matrix,a,b);
    // Single execution per predicate. Do not time the enclosing ownership
    // protocol here. The actor reporter emits both sites outside that loop.
    if(!optimize||!(x&64u)){
        const u64 t=ant::clockTicks();
        u8 result=original(obj,matrix,a,b);
        s.originalTicks+=ant::clockTicks()-t;
        ++s.native;s.nativeYes+=result!=0;
        return result;
    }
    const u64 t=ant::clockTicks();
    u8 result=angle<true>(obj,matrix,a,b,&s);
    s.fastTicks+=ant::clockTicks()-t;
    ++s.fast;s.fastYes+=result!=0;
    return result;
}
static void output(ProbeLog& log,u64 now,u64 span,u64 hz){
    if(!observe)return;
    for(int i=0;i<2;++i){
        auto& s=local.slots[i];
        if(!s.calls)continue;
        char line[500];
        snprintf(line,sizeof line,"HISTORY_ANGLE tid=%lu up=%llu span=%llu hz=%llu site=%d calls=%llu samples=%llu native=%llu native_ticks=%llu native_yes=%llu fast=%llu fast_ticks=%llu fast_yes=%llu fallback=%llu",
            GetCurrentThreadId(),now,span,hz,i,s.calls,s.native+s.fast,
            s.native,s.originalTicks,s.nativeYes,s.fast,s.fastTicks,s.fastYes,s.fallback);
        log.line(line);s={};
    }
}
static bool install(bool on,bool watch){
    if(!on&&!watch)return true;
    if(!valid())return false;
    optimize=on;
    Edit e[]={{create,5,watch?(ptr)probe<0>:(ptr)execute},{review,5,watch?(ptr)probe<1>:(ptr)execute}};
    const bool ok=commitEdits(e,2,valid);
    observe=watch&&ok;
    return ok;
}
}
