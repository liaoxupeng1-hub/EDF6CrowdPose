#pragma once
// Included inside nodes. Two independent slices of the eligible population.
// Loop includes native submissions. submitTicks is from a *different* arm:
// do not subtract these counts or times, and do not add submit to loop.
namespace costs {
enum Arm { normal,stages,submits,paths };
struct Stats {
    struct Slice {u64 groups,parts,ticks;} arm[2];
    u64 groups,parts,loopTicks,activeTicks,publishTicks;
    u64 subGroups,subParts,submitTicks,prev;
    u64 checked,unchanged;
    u32 seed;
    bool busy;
};
static thread_local Stats local{};
static inline u64 tick(){
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return u64(t.QuadPart);
}
static inline Arm choose(Stats& s){
    if(!s.seed)s.seed=GetCurrentThreadId()^0x5eb6c1ddu;
    s.seed^=s.seed<<13;s.seed^=s.seed>>17;s.seed^=s.seed<<5;
    const unsigned bits=s.seed&2047;
    return bits==0?stages:bits==1?submits:(bits==2&&flow::enabled)?paths:normal;
}
static __attribute__((noinline)) void report(Stats& t,u64 now){
    LARGE_INTEGER f;
    if(!QueryPerformanceFrequency(&f)||f.QuadPart<=0)return;
    const auto hz=u64(f.QuadPart);
    auto ns=[&](u64 ticks){return ticks/hz*1000000000ULL+(ticks%hz)*1000000000ULL/hz;};
    t.prev=now;
    char row[400];
    snprintf(row,sizeof row,"NODE_COST tid=%lu up=%llu n=%llu parts=%llu loop_ns=%llu activate_ns=%llu publish_ns=%llu sub_groups=%llu submit_n=%llu submit_ns=%llu",
        GetCurrentThreadId(),now,t.groups,t.parts,ns(t.loopTicks),ns(t.activeTicks),ns(t.publishTicks),
        t.subGroups,t.subParts,ns(t.submitTicks));
    ProbeLog log;
    log.line(row);
    flow::report(log,now,hz);
    const auto& a=t.arm[0];const auto& b=t.arm[1];
    if(a.groups||b.groups){
        snprintf(row,sizeof row,"NODE_DIRECT tid=%lu up=%llu old_groups=%llu old_parts=%llu old_ns=%llu direct_groups=%llu direct_parts=%llu direct_ns=%llu",
            GetCurrentThreadId(),now,a.groups,a.parts,ns(a.ticks),b.groups,b.parts,ns(b.ticks));
        log.line(row);
    }
    if(t.checked){
        snprintf(row,sizeof row,"NODE_GATE tid=%lu up=%llu groups=%llu parts=%llu checked=%llu unchanged=%llu",
            GetCurrentThreadId(),now,t.groups,t.parts,t.checked,t.unchanged);
        log.line(row);
    }
}
}
