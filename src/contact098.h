#pragma once
// Local to the two passes in EDF.dll's stack-owned sphere collector.
// The first pass reads property 2 for potential sight blockers. No result
// survives an ID, no physical body or hit is removed, no shape is retained.
namespace contact98 {
constexpr u32 collect=0x542b97,decision=0x542e26;
constexpr u32 sphereSite=0x542e05,sightSite=0x542f47;
constexpr u32 sphere=0x11aa270,sight=0x11a77c0;
static bool ready=false,blocker=false,timing=false;
static u32 expectedSight=0;
static void prepare(){
    // The complete original was checked before area97 may have acquired
    // the adjacent owner lookup. SwarmPerf may already own its own branch.
    ready=parts97::ownSearch() && swarm::collector(nullptr)
       && crowd::sig(0x542da0,1343,0xd254bd73);
}
static bool collector(){
    if(!ready||!parts97::ownSearch()||
       !crowd::sig(0x542da0,1343,0xd254bd73))return false;
    if(!area97::enabled)return swarm::collector(nullptr);
    // Validate every byte outside the pre-existing owner and team sites.
    if(!crowd::sig(swarm::start,1159,0x3366701b)||
       !crowd::sig(0x542d1c,12,0x4b6698f4)||
       !crowd::sig(0x542d35,107,0x440d39f6))return false;
    u8 team[13];
    if(!read(base+swarm::site,team,sizeof team))return false;
    constexpr u8 stock[]={0x48,0x3b,0x85,0xb8,3,0,0,0x0f,0x84,0xc7,2,0,0};
    if(memcmp(team,stock,sizeof team)&&!swarm::recognized(team))return false;
    u8 existing[area97::bytes],link[14];
    if(!read(base+area97::at,existing,sizeof existing))return false;
    auto target=ptr(uintptr_t(base)+area97::at+10+get<int32_t>(existing,6));
    jump(link,(ptr)area97::lookup);
    if(!equal(target,link,sizeof link))return false;
    memset(existing+6,0,4); // Only a validated displacement is normalized.
    u32 h=2166136261u;
    for(auto b:existing)h=(h^b)*16777619u;
    return h==0x4e2f916d;
}
static bool valid(){
    return collector() && crowd::sig(collect,57,0x7c961244) &&
        crowd::sig(decision,21,0xf73024e9) &&
        crowd::sig(0x11ad2e0,96,0x8283f767) && ant::batch::valid() &&
        get<ptr>(base,bullet::readerVT+0xe0)==base+0xdac070 &&
        crowd::sig(0xdac070,106,0xbf740cf6) &&
        crowd::sig(sphere,743,0xf663728c) && crowd::sig(sight,765,0xe3b7ae34);
}
struct First {u64 calls,live,property,other;};
struct Row {
    u64 calls,hits,items,widest,zero;
    u64 samples,sampledHits,ticks,worst,nested,discard;
};
struct Group {Row span[2];u64 decisions,empty,alternate;};
struct Meter {
    First first;
    Group groups[2];  // 0 outside, 1 inside a protected held-bomb call.
    u64 nesting,stamp;
    u32 sequence[2][2];
};
static thread_local Meter meter{};
using Check=u8(*)(u8*,u32,u32);
using Query=void(*)(u8*,u8*,u8*,u8**,u32);
static inline u8** alternate(u8* h){
    auto reader=get<u8*>(get<u8*>(h,0x100),0x58)+32;
    auto lookup=get<bullet::Property>(get<u8*>(reader,0),0xe8);
    return lookup(reader,get<u32>(h,0xf0),2,8);
}
static inline u8** original(u8* sys,u32 id){
    auto h=ant::Body(base+0x11ad2e0)(sys,id);
    return h?alternate(h):nullptr;
}
template<bool Measure> static inline u8** raw(u8* sys,u32 id,First* f){
    const auto world=get<u8*>(sys,0x58);
    if(!world||get<ptr>(world,32)!=base+bullet::readerVT||
       get<ptr>(base,bullet::readerVT+0x68)!=base+0xdac200||
       get<ptr>(base,bullet::readerVT+0xe8)!=base+0xdab360){
        if constexpr(Measure)++f->other;
        return original(sys,id);
    }
    const auto reader=world+32;
    const u32 index=id&0xffffffu;
    const auto items=get<u8*>(reader,24);
    if(index==0xffffffu||index>=get<u32>(reader,32))return nullptr;
    if(!items){
        if constexpr(Measure)++f->other;
        return original(sys,id);
    }
    auto row=items+size_t(index)*176;
    if(!(row[84]&3)||get<u32>(row,80)!=id)return nullptr;
    auto map=get<u8*>(reader,0xb8);
    const auto mask=get<u32>(reader,0xc4);
    if(!map||!mask||mask>65535||(mask&(mask+1u))){
        if constexpr(Measure)++f->other;
        return original(sys,id);
    }
    auto cell=area99::property<0x8001,4>(reader,id,index,map,mask);
    if(!cell)return nullptr;
    auto h=get<u8*>((u8*)cell,0);
    if(!h)return nullptr;
    if(get<ptr>(h,0x100)!=sys||get<u32>(h,0xf0)!=id){
        if constexpr(Measure)++f->other;
        return alternate(h);
    }
    if constexpr(Measure)++f->live;
    return area99::property<2,4>(reader,id,index,map,mask);
}
template<bool Measure> static u8** lookup(u8* sys,u32 id){
    if constexpr(!Measure)return raw<false>(sys,id,nullptr);
    else {
        auto& f=meter.first;
        ++f.calls;
        auto v=raw<true>(sys,id,&f);
        f.property+=v!=nullptr;
        return v;
    }
}
// The caller has already accepted one real sphere hit. With a zero-sized
// blocker list the native sight query returns before allocation or any
// callback, and its initialized hit count remains zero. Only the verified
// pure bool property test can be bypassed. Flag, callback and query behavior
// on nonempty lists must remain intact. Never carry over a prior property.
template<bool Measure> static u8 decide(u8* reader,u32 id,u32 count,u8* table){
    const auto call=get<Check>(table,0xe0);
    const bool known=table==base+bullet::readerVT&&ptr(call)==base+0xdac070&&
       get<u64>(base,0xdac070)==0xda8b20ec83485340ull;
    const bool clear=!count&&known&&base[sightSite]==0xe8&&get<u32>(base,sightSite+1)==expectedSight&&
       get<u64>(base,sight)==0x4157565355c48b48ull;
    if constexpr(Measure){
        auto& t=meter.groups[unsigned(bomb97::state.depth!=0)];
        ++t.decisions;t.empty+=clear;t.alternate+=!known;
    }
    if(clear)return 1;
    return call(reader,id,2);
}
// A and B do not include the subsequent damage drain. Drop any sample
// in which another instrumented query re-entered. Hit counts are from
// the returned collector, not inferred from the candidate list lengths.
template<unsigned Which> static void observe(u8* scene,u8* collectorOut,u8* input,u8** candidates,u32 n){
    auto fn=Query(base+(Which?sight:sphere));
    auto& m=meter;
    const unsigned whichBomb=bomb97::state.depth!=0;
    auto& a=m.groups[whichBomb].span[Which];
    ++a.calls;
    if constexpr(Which){
        a.items+=n;a.zero+=n==0;
        if(n>a.widest)a.widest=n;
    }
    const bool deeper=m.nesting++!=0;
    if(deeper){++a.nested;++m.stamp;}
    auto& rng=m.sequence[whichBomb][Which];
    rng=rng*1664525u+1013904223u;
    const bool time=(rng>>25)==0;
    const auto serial=m.stamp;
    u64 start=0;
    if(time){
        auto err=GetLastError();
        start=frame94::clock();
        SetLastError(err);
    }
    fn(scene,collectorOut,input,candidates,n);
    --m.nesting;
    bool hit=get<u32>(collectorOut,12)!=0;
    a.hits+=hit;
    if(time){
        auto err=GetLastError();
        const u64 end=frame94::clock();
        SetLastError(err);
        if(m.stamp!=serial||end<start){++a.discard;return;}
        ++a.samples;a.sampledHits+=hit;
        const auto dt=end-start;
        a.ticks+=dt;
        if(dt>a.worst)a.worst=dt;
    }
}
static void report(ProbeLog& log,u64 up){
    if(!timing||!logging||meter.nesting)return;
    auto& f=meter.first;char b[490];
    if(f.calls){
        snprintf(b,sizeof b,"AREA_BLOCKER tid=%lu up=%llu calls=%llu direct=%llu property=%llu other=%llu",
            GetCurrentThreadId(),up,f.calls,f.live,f.property,f.other);
        log.line(b);f={};
    }
    for(unsigned h=0;h<2;++h){
        auto& g=meter.groups[h];
        for(unsigned w=0;w<2;++w){
            auto& a=g.span[w];
            if(!a.calls&&(!g.decisions||w))continue;
            if(!w){a.items=a.calls;a.widest=a.calls!=0;}
            snprintf(b,sizeof b,"AREA_QUERY tid=%lu up=%llu bomb=%u stage=%u hz=%llu calls=%llu hits=%llu items=%llu widest=%llu zero=%llu samples=%llu sample_hits=%llu ticks=%llu worst=%llu nested=%llu discard=%llu decisions=%llu empty=%llu alternate=%llu",
                GetCurrentThreadId(),up,h,w,frame94::frequency,a.calls,a.hits,a.items,a.widest,a.zero,a.samples,
                a.sampledHits,a.ticks,a.worst,a.nested,a.discard,w?0ULL:g.decisions,w?0ULL:g.empty,w?0ULL:g.alternate);
            log.line(b);
        }
        g={};
    }
}
// Retain validated edits solely for later, startup-only collector owners.
// Never read or use them inside a query.
static Edit owned[4]{};
static int ownership=0;
[[maybe_unused]] static bool own(){
    if(ownership!=2*(int(blocker)+int(timing)))return false;
    for(int i=0;i<ownership;++i){
        const auto& e=owned[i];
        const u32 offset=e.r==decision?14u:0u;
        if(e.n<offset+5||e.replacement[offset]!=0xe8||!match(e.r,e.replacement,e.n))return false;
        auto target=ptr(uintptr_t(base)+e.r+offset+5+get<int32_t>(e.replacement,offset+1));
        u8 link[14];jump(link,e.handler);
        if(!equal(target,link,sizeof link))return false;
    }
    return true;
}
static void install(bool fast,bool measure){
    measure=measure&&logging&&frame94::enabled;
    if((!fast&&!measure)||timing||blocker)return;
    Edit changes[4]{};int n=0;
    if(fast){
        changes[n++]={collect,57,measure?(ptr)lookup<true>:(ptr)lookup<false>};
        changes[n++]={decision,21,measure?(ptr)decide<true>:(ptr)decide<false>};
    }
    if(measure){
        changes[n++]={sphereSite,5,(ptr)observe<0>};
        changes[n++]={sightSite,5,(ptr)observe<1>};
    }
    if(!valid()||!commitEdits(changes,n,valid)){
        logline("REFUSED AreaBlocker/AreaQueryClock fingerprint or ownership");
        return;
    }
    for(int i=0;i<n;++i)owned[i]=changes[i];
    ownership=n;
    expectedSight=get<u32>(base,sightSite+1);
    blocker=fast;timing=measure;
    if(blocker)logline("ACTIVE AreaBlocker property2 empty-list");
    if(timing)logline("ACTIVE AreaQueryClock calls=2 sample=1/128");
}
}
