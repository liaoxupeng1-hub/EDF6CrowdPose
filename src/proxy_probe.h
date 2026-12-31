#pragma once
// Per-thread, cumulative. QPC measures elapsed CPU-side time, including
// any descheduling. Ordered finish includes callbacks and their descendants.
static bool probeOn=false,lateHint=false;
namespace probe {
enum Route{packed,wide,four,split,native,routes};
struct LateSample {
    u64 ticks=0;
    int rigid=-1,prepared=0;
    bool timed=false,arm=false,armed=false,checked=false,hit=false,invalid=false,small=false;
};
struct LateTotals {
    u64 n=0,armed=0,checks=0,hits=0,mode2=0,late=0,scanned=0,prepared=0,invalid=0,small=0,ticks=0;
};
struct Sample {
    u64 input=0,middle=0;
    int active=0,bodyArm=-1;
    Route route=native;
    LateSample hint;
};
struct Bucket {
    u64 n=0,input=0,unknown=0,active=0,tail=0,prep=0,finish=0,total=0;
};
struct Totals {
    Bucket bins[routes],body[2];
    LateTotals hints[2];
    u64 calls=0,samples=0,nested=0,prev=0;
    u32 seed=0;
    bool busy=false;
};
static thread_local Totals local;
static inline u64 clock(){
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    return u64(now.QuadPart);
}
static __attribute__((noinline)) void report(Totals& t,u64 now){
    LARGE_INTEGER freq;
    if(!QueryPerformanceFrequency(&freq)||freq.QuadPart<=0)return;
    auto ns=[&](u64 ticks){
        u64 f=u64(freq.QuadPart);
        return ticks/f*1000000000ULL+(ticks%f)*1000000000ULL/f;
    };
    t.prev=now;
    ProbeLog log;
    char line[512];
    auto tid=GetCurrentThreadId();
    snprintf(line,sizeof line,"PROXY_SUM tid=%lu up=%llu calls=%llu samples=%llu nested=%llu",
        tid,now,t.calls,t.samples,t.nested);
    log.line(line);
    const char* names[]={"pack","wide","four","split","native"};
    for(int j=0;j<2;++j){
        const auto& h=t.hints[j];
        if(h.n){
            snprintf(line,sizeof line,"PROXY_HINT tid=%lu up=%llu arm=%d n=%llu armed=%llu checks=%llu hits=%llu mode2=%llu late=%llu scanned=%llu prepared=%llu invalid=%llu small=%llu prep_ns=%llu",
                tid,now,j,h.n,h.armed,h.checks,h.hits,h.mode2,h.late,h.scanned,h.prepared,h.invalid,h.small,ns(h.ticks));
            log.line(line);
        }
        auto& hit=t.body[j];if(!hit.n)continue;
        snprintf(line,sizeof line,"NODE_BODY tid=%lu up=%llu arm=%d groups=%llu inputs=%llu finish_ns=%llu total_ns=%llu",
            tid,now,j,hit.n,hit.active,ns(hit.finish),ns(hit.total));
        log.line(line);
    }
    for(int i=0;i<routes;i++){
        auto& b=t.bins[i];
        if(!b.n)continue;
        snprintf(line,sizeof line,"PROXY_COST tid=%lu route=%s n=%llu input=%llu unknown=%llu active=%llu tail=%llu prep_ns=%llu finish_ns=%llu total_ns=%llu",
            tid,names[i],b.n,b.input,b.unknown,b.active,b.tail,ns(b.prep),ns(b.finish),ns(b.total));
        log.line(line);
    }
}
static inline bool selected(Totals& t){
    // A fixed stride aliases the formation's enemy and model order.
    if(!t.seed)t.seed=0xd783e145u^GetCurrentThreadId();
    t.seed^=t.seed<<13;t.seed^=t.seed>>17;t.seed^=t.seed<<5;
    return !(t.seed&255u);
}
static inline void record(Totals& t,const Sample& sample,u64 start,u64 end){
    if(sample.hint.timed){
        const auto& v=sample.hint;
        auto& h=t.hints[v.arm];
        ++h.n;h.ticks+=v.ticks;h.armed+=v.armed;h.checks+=v.checked;h.hits+=v.hit;
        h.invalid+=v.invalid;h.small+=v.small;
        if(v.rigid>=0){
            ++h.mode2;h.late+=v.rigid>=8;h.scanned+=v.rigid;h.prepared+=v.prepared;
        }
    }
    auto& b=t.bins[sample.route];
    ++t.samples;++b.n;
    if(sample.input<=maxNodes)b.input+=sample.input;
    else ++b.unknown;
    b.active+=sample.active;
    b.tail+=(sample.active%8>=5);
    if(sample.route!=native){
        b.prep+=sample.middle-start;
        b.finish+=end-sample.middle;
    }
    b.total+=end-start;
    if(sample.bodyArm>=0){
        auto& v=t.body[sample.bodyArm];++v.n;v.active+=sample.active;
        v.finish+=end-sample.middle;v.total+=end-start;
    }
}
}
