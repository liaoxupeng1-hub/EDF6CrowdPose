#pragma once
// Inside actorProbe::foot86. Only a coarse span rejection can reach scan().
// All active output bases were already range/alignment checked by the caller.
namespace gap89 {
static bool enabled=false;
enum class State:u8 {outside,hole,overlap,other};
struct Gap {
    State state=State::outside;
    uintptr_t from,to;
    // Find one maximal free interval by testing every physical write. No
    // reordering, sorting, pointer caching or second scan of the destinations.
    __attribute__((noinline)) bool scan(uintptr_t p,uintptr_t end,u8* const* nodes,int count){
        if(!enabled)return false;
        uintptr_t first=0,last=UINTPTR_MAX;
        for(int i=0;i<count;++i){
            auto a=uintptr_t(nodes[i])+96,b=a+64;
            if(b<=p)first=std::max(first,b);
            else if(end<=a)last=std::min(last,a);
            else {state=State::overlap;return false;}
        }
        from=first;to=last;state=State::hole;
        return true;
    }
    // Input [p,end) is range checked including overflow by the caller.
    inline bool accept(uintptr_t p,uintptr_t end,u8* const* nodes,int count){
        if(state==State::outside)return scan(p,end,nodes,count);
        if(state==State::hole&&p>=from&&end<=to)return true;
        state=State::other;return false;
    }
};
struct Count { u64 trial,spanHit,recovered,alias,second,late; };
static thread_local Count counts[2]{};
static inline void sample(int source,State state,bool ok){
    if(!enabled)return;
    auto& m=counts[source];++m.trial;
    if(state==State::outside)return;
    ++m.spanHit;
    if(state==State::overlap)++m.alias;
    else if(state==State::other)++m.second;
    else if(ok)++m.recovered;
    else ++m.late;
}
static void output(ProbeLog& log,int source,u64 up,u64 span,u64 hz){
    auto& m=counts[source];if(!m.trial)return;
    char line[416];
    snprintf(line,sizeof line,"MATRIX_GAP tid=%lu up=%llu span=%llu hz=%llu source=%d trial=%llu span_hit=%llu recovered=%llu alias=%llu second=%llu late=%llu",
        GetCurrentThreadId(),up,span,hz,source,m.trial,m.spanHit,m.recovered,m.alias,m.second,m.late);
    log.line(line);m={};
}
}
