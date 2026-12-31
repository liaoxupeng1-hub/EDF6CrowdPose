#pragma once
// Inside frame94. Clock samples are completed calls in each reporting window,
// including long intervals. Do not add these fields to FRAME_BAND or GAP_TOTAL.
namespace step99 {
static bool enabled=false;
enum Part:unsigned { row,physics,body,finish,number };
struct Bin {u64 n,ticks,peak,samples,sampledTicks,cycles;};
struct Begin {u64 at,cycles;bool sampled;};
struct Item {Bin b[number];};
struct Pool {
    Item step[3];
    Begin begin[number];
    unsigned seed;
};
static thread_local Pool pool{};
static inline void start(Part p,u64 now){
    if(!enabled)return;
    auto& b=pool.begin[p];
    b={now,0,false};
    auto& k=pool.seed;
    if(!k)k=0x83acc921u;
    k^=k<<13;k^=k>>17;k^=k<<5;
    if((k&15u)==0){
        Preserve env;
        b.sampled=QueryThreadCycleTime(GetCurrentThread(),&b.cycles)!=0;
    }
}
static inline void end(Part p,u64 now){
    if(!enabled)return;
    auto& b=pool.begin[p];
    const auto ordinal=state.f.a.ends;
    if(!b.at||now<b.at||ordinal>=3){b={};return;}
    auto& a=pool.step[ordinal].b[p];
    const auto d=now-b.at;
    ++a.n;a.ticks+=d;
    if(d>a.peak)a.peak=d;
    if(b.sampled){
        Preserve env;
        u64 z;
        if(QueryThreadCycleTime(GetCurrentThread(),&z)&&z>=b.cycles){
            ++a.samples;a.sampledTicks+=d;a.cycles+=z-b.cycles;
        }
    }
    b={};
}
struct Signal {
    u64 start,poll,cleanup,since,seen,paired;
    uintptr_t event;
    bool active,invalid,cleaning;
};
struct Totals{
    u64 n,ticks,poll,clean,none,multiple,invalid,pairs,peak,peakPoll,peakClean,peakBad;
};
static thread_local Signal sig{};
static thread_local Totals sum{};
// A separate source tag, never sync97::current. It cannot enable event waiting.
static inline void signalBegin(u8* value,u8* result){
    if(!sig.active)return;
    ++sig.seen;
    if(value!=result||sig.event||sig.cleaning||sig.start){sig.invalid=true;return;}
    sig.event=uintptr_t(value);sig.start=clock();
    watch99::publish(watch99::signal);
}
static inline void signalEnd(u8* ev,u8 set){
    if(!sig.active)return;
    const auto t=clock();
    if(!sig.event||sig.event!=uintptr_t(ev)+8||set||!sig.start||t<sig.start)sig.invalid=true;
    else{sig.poll+=t-sig.start;++sig.paired;}
    sig.event=0;sig.start=0;
    watch99::publish(watch99::state);
}
static inline void cleanBegin(){
    Preserve env;
    if(sig.cleaning||sig.event)sig.invalid=true;
    sig.cleaning=true;sig.since=clock();
    watch99::publish(watch99::release);
}
static inline void cleanEnd(){
    Preserve env;
    const auto t=clock();
    if(!sig.cleaning||t<sig.since)sig.invalid=true;
    else sig.cleanup+=t-sig.since;
    sig.cleaning=false;
    watch99::publish(watch99::state);
}
static inline void stateStart(){
    if(enabled){sig={};sig.active=sync97::timing;}
}
static inline void stateEnd(u64 elapsed){
    if(!sig.active)return;
    sig.active=false;
    ++sum.n;sum.ticks+=elapsed;
    const bool bad=sig.invalid||sig.cleaning||sig.seen!=sig.paired||sig.event||
                   sig.poll>elapsed||sig.cleanup>elapsed-sig.poll;
    if(bad)++sum.invalid;
    else{
        sum.poll+=sig.poll;sum.clean+=sig.cleanup;sum.pairs+=sig.paired;
        sum.none+=!sig.seen;sum.multiple+=sig.seen>1;
    }
    if(elapsed>sum.peak){
        sum.peak=elapsed;sum.peakBad=bad;
        sum.peakPoll=bad?0:sig.poll;sum.peakClean=bad?0:sig.cleanup;
    }
}
static void output(ProbeLog& log,u64 up){
    if(!enabled)return;
    char b[1320];
    auto& s=sum;
    if(s.n){
        snprintf(b,sizeof b,"STATE_WAIT tid=%lu up=%llu hz=%llu n=%llu ticks=%llu signal=%llu cleanup=%llu none=%llu multi=%llu invalid=%llu pairs=%llu peak=%llu peak_signal=%llu peak_cleanup=%llu peak_bad=%llu",
                 GetCurrentThreadId(),up,frequency,s.n,s.ticks,s.poll,s.clean,s.none,s.multiple,s.invalid,
                 s.pairs,s.peak,s.peakPoll,s.peakClean,s.peakBad);
        log.line(b);s={};
    }
    for(unsigned j=0;j<3;++j){
        auto& a=pool.step[j];
        if(!(a.b[0].n|a.b[1].n|a.b[2].n|a.b[3].n))continue;
        int n=snprintf(b,sizeof b,"STEP_WORK tid=%lu up=%llu hz=%llu ordinal=%u",GetCurrentThreadId(),up,frequency,j+1);
        for(unsigned k=0;k<number;k++){
            auto& w=a.b[k];
            n+=snprintf(b+n,sizeof b-n," n%u=%llu t%u=%llu peak%u=%llu samples%u=%llu sampled%u=%llu cycles%u=%llu",
                       k,w.n,k,w.ticks,k,w.peak,k,w.samples,k,w.sampledTicks,k,w.cycles);
        }
        log.line(b);a={};
    }
    for(auto& b0:pool.begin)b0={};
}
}
