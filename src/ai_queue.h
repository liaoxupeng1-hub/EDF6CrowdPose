#pragma once
// Observe scalar fields at the existing outer StepTargets boundary, never
// acquire a command, change an event or touch an AI agent. No new game site.
namespace aiwatch {
static bool enabled=false;
constexpr u32 manager=0x20b2ab8;
static bool valid(){
    return imageRange(manager,8)&&crowd::sig(0x705ae0,29,0x1275ce1e)&&
        crowd::sig(0xec1f0,230,0x55f69b61)&&crowd::sig(0x51d00,93,0x687ff0bc)&&
        crowd::sig(0x51f00,86,0xb19565c1)&&crowd::sig(0xeaeca,36,0xa2408904)&&
        crowd::sig(0x51c98,63,0xf5c3cac4);
}
struct Counters{
    u64 at=0,n=0,miss=0,sum=0,peak=0,over=0,low=0,empty=0;
    u32 room=576;
    void record(u32 age,u32 slots){
        ++n;sum+=age;
        if(age>peak)peak=age;
        over+=age>=100000;
        low+=slots<13;empty+=slots<2;
        if(room>slots)room=slots;
    }
};
static thread_local Counters state;
static bool take(Counters& r){
    auto m=get<u8*>(base,manager);
    if(!ant::aligned(m))return false;
    // A single bounded copy. Concurrent changes can affect our sample;
    // invalid samples are skipped, never fed back into gameplay.
    u8 snap[0x60];
    if(!read(m+0x68,snap,sizeof snap)||get<u8*>(base,manager)!=m)return false;
    auto capacity=get<u32>(snap,0xc4-0x68);
    auto left=get<u32>(snap,0xb8-0x68),back=get<u32>(snap,0xb0-0x68);
    auto bits=get<u32>(snap,0);
    if(capacity!=576||back>576||left>576||left+back>576||bits>0x42700000u)return false;
    // Convert the validated positive binary32 clock to rounded microseconds
    // without raising an inexact exception if a caller unmasks MXCSR.
    const u32 exponent=bits>>23;
    u32 us=0;
    if(exponent>=106){
        const unsigned shift=150-exponent;
        const u64 scaled=u64((bits&0x7fffffu)|0x800000u)*1000000ull;
        us=u32((scaled+(1ull<<(shift-1)))>>shift);
    }
    r.record(us,left+back);
    return true;
}
static __attribute__((noinline)) void observe(){
    auto& r=state;
    const unsigned csr=_mm_getcsr();
    if(!take(r))++r.miss;
    if(!r.at)r.at=GetTickCount64();
    if(((r.n+r.miss)&15)==0){
        u64 now=GetTickCount64();
        if(now-r.at>=5000){
            char line[224];
            std::snprintf(line,sizeof line,"AI_QUEUE tid=%lu up=%llu span=%llu n=%llu miss=%llu age_us=%llu peak_us=%llu ge100=%llu room=%d lt13=%llu lt2=%llu",
                GetCurrentThreadId(),now,now-r.at,r.n,r.miss,r.sum,r.peak,r.over,r.n?int(r.room):-1,r.low,r.empty);
            logline(line);
            impact::report();
            r={};r.at=now;
        }
    }
    _mm_setcsr(csr);
}
}
