#pragma once
// Included within targets. This is independent of the single-team index.
// TARGET_SCORE.multi remains the number encountering multiple nonempty sides.
namespace team90 {
static bool enabled=false;
enum Route:unsigned char { none,prior,completed,limit,policy,tree,partner,changed,routes };
// One advisory bit per originating team. Never hold an object or a target.
// A stale bit can only send a request to the complete original search.
static bool yield91=false;
static thread_local u64 declined91=0;
enum Retry:unsigned char {fresh,learned,compare,bypass};
struct Ticket { u32 nodes=0; Route route=none; Retry retry=fresh; };
struct Family {u64 calls,walks,nodes;};
struct Cost {u64 n,ok,nodes,ticks,peak;};
struct Meter {
    struct Yield {u64 learned,eligible,bypass,old,oldTicks,trial,trialTicks;} yield;
    u64 why[routes],nodes;
    Family family[13];
    Cost cost[2][5];
};
static thread_local Meter meter{};
static inline void record(const Ticket& q,unsigned family,u64 ticks,bool timed){
    auto& m=meter;
    const bool ok=q.route==completed;
    ++m.why[q.route];
    auto& y=m.yield;
    if(q.retry==learned)++y.learned;
    if(q.retry==compare){++y.eligible;++y.old;y.oldTicks+=ticks;}
    if(q.retry==bypass){
        ++y.eligible;++y.bypass;
        if(timed){++y.trial;y.trialTicks+=ticks;}
    }
    auto& f=m.family[family];++f.calls;
    if(ok){++f.walks;f.nodes+=q.nodes;m.nodes+=q.nodes;}
    if(!timed)return;
    const int band=!q.nodes?4:q.nodes<32?0:q.nodes<128?1:q.nodes<512?2:3;
    auto& c=m.cost[q.route!=prior][band];
    ++c.n;c.ok+=ok;c.nodes+=q.nodes;c.ticks+=ticks;c.peak=std::max(c.peak,ticks);
}
static void flush(ProbeLog& log,DWORD id,u64 up,u64 span,u64 hz){
    auto& m=meter;auto a=m.why;
    char text[512];
    u64 samples[2]{},total=0;
    for(unsigned i=1;i<routes;++i)total+=a[i];
    for(int i=0;i<2;++i)for(auto& c:m.cost[i])samples[i]+=c.n;
    snprintf(text,sizeof text,"TARGET_TEAMS tid=%lu up=%llu span=%llu hz=%llu calls=%llu walks=%llu fast=%llu nodes=%llu sampled_old=%llu sampled_new=%llu limit=%llu policy=%llu tree=%llu partner=%llu changed=%llu",
        id,up,span,hz,total,a[completed],a[completed],m.nodes,samples[0],samples[1],a[limit],a[policy],a[tree],a[partner],a[changed]);
    log.line(text);
    if(yield91){
        auto& y=m.yield;
        snprintf(text,sizeof text,"TEAM_YIELD tid=%lu up=%llu span=%llu hz=%llu learned=%llu eligible=%llu bypass=%llu old=%llu old_ticks=%llu trial=%llu trial_ticks=%llu",
            id,up,span,hz,y.learned,y.eligible,y.bypass,y.old,y.oldTicks,y.trial,y.trialTicks);
        log.line(text);
    }
    for(int i=0;i<13;++i){
        auto& f=m.family[i];if(!f.calls)continue;
        snprintf(text,sizeof text,"TEAM_CLASS tid=%lu up=%llu span=%llu hz=%llu family=%d calls=%llu walks=%llu nodes=%llu",
           id,up,span,hz,i,f.calls,f.walks,f.nodes);
        log.line(text);
    }
    for(int i=0;i<2;++i)for(int j=0;j<5;++j){
        auto& c=m.cost[i][j];if(!c.n)continue;
        snprintf(text,sizeof text,"TEAM_COST tid=%lu up=%llu span=%llu hz=%llu arm=%d band=%d n=%llu ok=%llu nodes=%llu ticks=%llu peak=%llu",
           id,up,span,hz,i,j,c.n,c.ok,c.nodes,c.ticks,c.peak);
        log.line(text);
    }
    m={};
}
}
