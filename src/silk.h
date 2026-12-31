#pragma once
// Only the spider string's adjacent-point box query. No geometry culling,
// allegiance inference or reuse of groups between strings or segments.
namespace silk {
constexpr u32 site=0x27d1d4,collector=0x1768f40;
constexpr ant::Range signatures[]={
    {0x27c24b,62,0x907c6ef6},{0x11a6b00,87,0xa27c1ae2},
    {0x27d185,111,0x4ddc1dff},{0x27d31f,45,0x81636c5b},
    {0x11a70b0,976,0x721815e5},{0x11aa760,60,0xc310b059},{0xe4d260,276,0xa74396a9},
    {0x109da0,610,0x4ce67c75},{0x11a9ec0,112,0x889f9aa4},
    {0x11ad2e0,96,0x8283f767},{0x108200,89,0x826678c0}
};
static bool valid(){
    for(auto x:signatures)if(!crowd::sig(x.r,x.n,x.h))return false;
    return get<ptr>(base,collector)==base+0x109da0&&get<ptr>(base,0x1ae2b08+0x30)==base+0x11aa760&&
           get<ptr>(base,bullet::readerVT+0x1b8)==base+0xe4d260&&ant::batch::valid();
}
static bool sample=false,probeOn=false;
constexpr int ungrouped=-2;
constexpr int threshold=32;
static std::atomic<bool> seen{};
enum ProbeMode { Direct,Empty,Filtered,Output,Unknown,Modes };
struct ProbeBin {
    u32 count,team,callback,timed;
    u64 raw,ids,ticks,firstTicks;
};
struct SplitBin {
    u64 count,raw,ids,ticks,addTicks,repeats,peak;
};
struct TeamBin {
    u64 count,raw,ants,spiders,wouldReject,faults;
};
enum Detail { Legacy, Split, Team };
struct Stats {
    u32 seed;
    u64 calls,trial,groups,parts,pass,last;
    ant::Observation cost[3][2];
    u32 probeSeed,overlap;
    ProbeBin bins[Modes];
    SplitBin split[Modes];
    TeamBin team;
};
static thread_local Stats stats{};
static thread_local bool probing=false;
static void reportProbe(const Stats& s){
    static const char* const tags[]={"direct","empty","filtered","output","unknown"};
    ProbeLog batch;
    char buf[320];
    auto tid=GetCurrentThreadId();
    u64 completed=0;
    for(auto& bin:s.bins)completed+=bin.count;
    auto up=GetTickCount64();
    snprintf(buf,sizeof buf,"SILK_PROBE tid=%lu calls=%llu sampled=%llu overlap=%lu up=%llu",tid,s.calls,completed,s.overlap,up);
    batch.line(buf);
    LARGE_INTEGER hz;QueryPerformanceFrequency(&hz);
    auto ns=[&](u64 n){return u64(double(n)*(1.e9/hz.QuadPart));};
    for(int i=0;i<Modes;++i){
        const auto& b=s.bins[i];
        if(!b.count)continue;
        snprintf(buf,sizeof buf,"SILK_QUERY tid=%lu mode=%s n=%lu raw=%llu ids=%llu ns=%llu team=%lu cb=%lu timed=%lu add_ns=%llu",
            tid,tags[i],b.count,b.raw,b.ids,ns(b.ticks),b.team,b.callback,b.timed,ns(b.firstTicks));
        batch.line(buf);
    }
    for(int i=Empty;i<=Output;++i){
        const auto& b=s.split[i];
        if(!b.count)continue;
        snprintf(buf,sizeof buf,"SILK_SPLIT tid=%lu mode=%s n=%llu raw=%llu ids=%llu total_ns=%llu add_ns=%llu repeats=%llu max_raw=%llu up=%llu",
            tid,tags[i],b.count,b.raw,b.ids,ns(b.ticks),ns(b.addTicks),b.repeats,b.peak,up);
        batch.line(buf);
    }
    const auto& t=s.team;
    if(t.count){
        snprintf(buf,sizeof buf,"SILK_TEAM tid=%lu n=%llu raw=%llu ant=%llu spider=%llu would_reject=%llu faults=%llu up=%llu",
            tid,t.count,t.raw,t.ants,t.spiders,t.wouldReject,t.faults,up);
        batch.line(buf);
    }
}
static void report(Stats& s){
    if(probeOn)reportProbe(s);
    if(sample){
        char msg[224];
        snprintf(msg,sizeof msg,"SILK tid=%lu calls=%llu trial=%llu groups=%llu parts=%llu pass=%llu",
            GetCurrentThreadId(),s.calls,s.trial,s.groups,s.parts,s.pass);
        logline(msg);
        for(int b=0;b<3;++b){
            auto& x=s.cost[b][0];auto& y=s.cost[b][1];
            if(!x.samples&&!y.samples)continue;
            snprintf(msg,sizeof msg,"SILK_TIME tid=%lu bin=%d old=%llu,%llu,%llu new=%llu,%llu,%llu",
                GetCurrentThreadId(),b,x.samples,x.ids,x.ns,y.samples,y.ids,y.ns);
            logline(msg);
        }
    }
    auto seed=s.seed,probeSeed=s.probeSeed;s={};s.seed=seed;s.probeSeed=probeSeed;s.last=GetTickCount64();
}
struct Relay {
    alignas(16) u8 receiver[0x90];
    u8 *real,*world;
    u32 groups,parts,pass;
    // Metadata lasts only through this query. Never cache ID contents.
    u8* reader;
    ant::batch::Column handles,active;
    u32 probe;
    bullet::Flat flat;
};
static int expand(void* opaque){
    auto& r=*static_cast<Relay*>(opaque);
    auto p=bullet::reader();
    if(!p||uintptr_t(r.world)!=get<uintptr_t>(base,ant::systemPtr)+16)return -1;
    if(!r.reader){
        if(get<ptr>(base,bullet::readerVT+0x68)!=base+0xdac200||
           get<ptr>(base,bullet::readerVT+0xe8)!=base+0xdab360||
           !r.handles.open(p+0xb8,0x8001)||!r.active.open(p+0xb8,1))return -1;
        r.reader=p;
    }else if(p!=r.reader)return -1;
    u32 slot=r.probe&0xffffff;
    if(slot==0xffffff||slot>=get<u32>(p,32))return -1;
    auto bodies=get<u8*>(p,24);
    if(!ant::aligned(bodies))return -1;
    auto b=bodies+size_t(slot)*176;
    if(!(b[84]&3)||get<u32>(b,80)!=r.probe)return -1;
    auto h=r.handles.readAt(slot);
    if(!ant::aligned(h)||get<ptr>(h,0x100)!=r.world||get<u32>(h,0xf0)!=r.probe)return -1;
    // 109DA0 only consumes owner properties when filters are enabled.
    // No property at all means the original appends just the incoming ID.
    if(slot>=r.active.count||!(get<u32>(r.active.bits,(slot>>5)*4)&(1u<<(slot&31))))return ungrouped;
    auto g=get<u8*>(r.active.values,slot*8);
    if(!ant::aligned(g))return -1;
    r.flat.group=g;
    return bullet::flatten(&r.flat);
}
static bool ordinary(u8* c){
    return get<ptr>(c,0)==base+collector&&get<u16>(c,40)==0x100&&!get<ptr>(c,48)&&!c[56]&&!get<ptr>(c,128);
}
// Re-read this group's live world, generation, handle and active list.
// No partial write if the native allocator needs to grow the list.
static bool append(Relay* r,u32 id){
    auto c=r->real;
    auto out=get<bullet::IDs>(c,24);
    if(!out.p||(uintptr_t(out.p)&3)||out.size<0||out.size>=bullet::capacity(out)||
       !ordinary(c)||get<ptr>(c,8)!=r->world)return false;
    r->probe=id;
    int count=ant::checked(nullptr,expand,r);
    if(count==ungrouped){
        out.p[out.size]=id;
        bullet::length(c+24,out.size+1);
        return true;
    }
    if(count<0||count>bullet::capacity(out)-out.size)return false;
    if(count){
        memcpy(out.p+out.size,r->flat.ids,size_t(count)*4);
        bullet::length(c+24,out.size+count);
        ++r->groups;r->parts+=count;
    }
    return true;
}
static void receive(Relay* r,u32 id){
    if(!r->pass&&append(r,id))return;
    // Once the layout or capacity is unsuitable, keep the rest of the
    // original query completely native. It may allocate or call user filters.
    ++r->pass;
    bullet::Add(base+0x109da0)(r->real,id);
}
static __attribute__((noinline)) void query(u8* c,u8* world,u8* a,u8* b,u8* ext,bool control){
    auto native=gather::Box(base+0x11a70b0);
    if(control||!ordinary(c)||get<ptr>(c,8)||uintptr_t(b)!=uintptr_t(a)+0x90||
       uintptr_t(world)!=get<uintptr_t>(base,ant::systemPtr)+16||
       get<ptr>(base,collector)!=base+0x109da0||!bullet::reader()||
       get<ptr>(base,0x1ae2b08+0x30)!=base+0x11aa760||
       get<ptr>(base,bullet::readerVT+0x1b8)!=base+0xe4d260)
        return native(c,world,a,b,ext);
    static const ptr methods[]={(ptr)receive};
    Relay r;
    r.real=c;r.world=world;r.groups=r.parts=r.pass=0;r.reader=nullptr;
    auto table=methods;
    // The native synchronous query reads only the virtual first entry
    // and the mask field. Mirror query setup and cleanup on the real list.
    memcpy(r.receiver,&table,8);
    memcpy(r.receiver+16,c+16,4);
    memcpy(c+8,&world,8);
    memset(c+32,0,4);
    {
        struct Clear {u8* c;~Clear(){memset(c+8,0,8);}} cleanup{c};
        native(r.receiver,world,a,b,ext);
    }
    if(sample){++stats.trial;stats.groups+=r.groups;stats.parts+=r.parts;stats.pass+=r.pass;}
    if(logging){
        if(r.groups&&!seen.load(std::memory_order_relaxed)&&!seen.exchange(true))
            logline("USED SilkGroups active parts=",r.parts,true);
    }
}
// The probe never edits a shared virtual table. A private collector observes
// one synchronous query and forwards every ID to the real collector.
// Legacy times only the first add. Split times every add in a disjoint
// sample. Team is untimed and never changes a dispatch or its filter.
struct Observer {
    alignas(16) u8 receiver[0x90];
    u8* real;
    u64 calls,firstTicks;
    u64 addTicks,repeats;
    u32 last;
};
static void forward(Observer* r,u32 id){
    auto add=bullet::Add(base+0x109da0);
    if(++r->calls!=1)return add(r->real,id);
    auto before=ant::clockTicks();
    add(r->real,id);
    r->firstTicks=ant::clockTicks()-before;
}
static void splitAdd(Observer* r,u32 id){
    if(r->calls&&r->last==id)++r->repeats;
    r->last=id;
    ++r->calls;
    auto before=ant::clockTicks();
    bullet::Add(base+0x109da0)(r->real,id);
    r->addTicks+=ant::clockTicks()-before;
}
// Count only a possible 109EA8 early return on a live, known actor.
// Read each property afresh before its dispatch. This is an estimate,
// never an authorization to drop the call or retain a game pointer.
static int checkTeam(void* opaque){
    auto r=static_cast<Observer*>(opaque);
    auto c=r->real;
    if(c[56]!=1||get<u16>(c,40)!=0x100||get<ptr>(c,48)||
       get<ptr>(base,bullet::readerVT+0x68)!=base+0xdac200||
       get<ptr>(base,bullet::readerVT+0xe8)!=base+0xdab360)return 0;
    auto world=get<u8*>(c,8);
    ant::batch::View view;
    if(uintptr_t(world)!=get<uintptr_t>(base,ant::systemPtr)+16||!view.open(world))return 0;
    auto owner=view.resolve(world,r->last);
    if(!ant::aligned(owner))return 0;
    auto vt=get<u8*>(owner,0);
    int kind=vt==base+insects::table[0]?1:vt==base+insects::table[1]?2:0;
    if(!kind||get<ptr>(owner,0x28)!=owner||owner[0x2e8])return 0;
    auto weak=get<u8*>(owner,0x30);
    if(!ant::aligned(weak)||__atomic_load_n(reinterpret_cast<const int*>(weak+8),__ATOMIC_ACQUIRE)<=0)return 0;
    auto t=get<u8*>(base,ant::table);
    if(!ant::aligned(t))return 0;
    auto rows=get<u8*>(t,0x38);auto size=get<u64>(t,0x48);
    auto src=get<u32>(c,60),dst=get<u32>(owner,0x314);
    if(!ant::aligned(rows)||size>64||src>=size)return 0;
    auto row=rows+src*56;
    auto rel=get<u8*>(row,24);auto n=get<u64>(row,40);
    if(!rel||n>64||dst>=n)return 0;
    return kind|(get<int>(rel,dst*4)==get<int>(c,64)?4:0);
}
static void teamAdd(Observer* r,u32 id){
    auto& t=stats.team;
    ++t.raw;
    if(!t.faults){
        r->last=id;
        int result=ant::checked(nullptr,checkTeam,r);
        if(result<0)++t.faults; // Pause classification for this reporting window.
        else{
            t.ants+=(result&1)!=0;
            t.spiders+=(result&2)!=0;
            t.wouldReject+=(result&4)!=0;
        }
    }
    bullet::Add(base+0x109da0)(r->real,id);
}
static bool knownFilter(u8* c){
    auto cb=get<ptr>(c,128);
    if(!cb)return true;
    // Only the original inline spider callback. A different callable,
    // including a heap-backed closure, keeps the existing route.
    return cb==c+72&&get<ptr>(c,72)==base+0x17a3118&&get<ptr>(c,80)==base+0x27dd80&&
        get<ptr>(c,88)&&get<ptr>(base,0x17a3118+16)==base+0x27e120;
}
static bool canObserve(u8* c,u8* world,u8* a,u8* b,int prev){
    // Any existing accelerated case must use the exact 0.6.2 route.
    return get<ptr>(c,0)==base+collector&&get<u16>(c,40)==0x100&&!get<ptr>(c,48)&&
        c[56]<=1&&knownFilter(c)&&(prev<threshold||!ordinary(c))&&
        !get<ptr>(c,8)&&uintptr_t(b)==uintptr_t(a)+0x90&&
        uintptr_t(world)==get<uintptr_t>(base,ant::systemPtr)+16&&
        get<ptr>(base,collector)==base+0x109da0&&bullet::reader()&&
        get<ptr>(base,0x1ae2b08+0x30)==base+0x11aa760&&
        get<ptr>(base,bullet::readerVT+0x1b8)==base+0xe4d260;
}
static __attribute__((noinline)) void probeBox(u8* c,u8* world,u8* a,u8* b,u8* ext,int prev,bool relay,Detail detail=Legacy){
    probing=true;
    struct Leave { ~Leave(){probing=false;} } leave;
    auto native=gather::Box(base+0x11a70b0);
    auto supported=canObserve(c,world,a,b,prev);
    const bool team=supported&&c[56];
    const bool callback=supported&&get<ptr>(c,128);
    u64 ticks,raw=0,firstTicks=0;
    ProbeMode mode;
    if(!supported||!relay){
        if(detail!=Legacy){
            if(prev>=threshold)return query(c,world,a,b,ext,false);
            return native(c,world,a,b,ext);
        }
        auto before=ant::clockTicks();
        if(prev>=threshold)query(c,world,a,b,ext,false);
        else native(c,world,a,b,ext);
        ticks=ant::clockTicks()-before;
        mode=supported?Direct:Unknown;
    }else{
        static const ptr methods[]={(ptr)forward,(ptr)splitAdd,(ptr)teamAdd};
        Observer r{};
        auto table=methods+detail;
        r.real=c;
        memcpy(r.receiver,&table,8);memcpy(r.receiver+16,c+16,4);
        memcpy(c+8,&world,8);memset(c+32,0,4);
        {
            struct Clear {u8* c;~Clear(){memset(c+8,0,8);}} cleanup{c};
            if(detail==Team){
                ++stats.team.count;
                return native(r.receiver,world,a,b,ext);
            }
            auto before=ant::clockTicks();
            native(r.receiver,world,a,b,ext);
            ticks=ant::clockTicks()-before;
        }
        raw=r.calls;firstTicks=r.firstTicks;
        // A raw candidate is a collector dispatch. A zero length after a
        // dispatch need not mean team rejection (stale ID, inactive part...).
        mode=get<u32>(c,32)?Output:raw?Filtered:Empty;
        if(detail==Split){
            auto& d=stats.split[mode];
            ++d.count;d.raw+=raw;d.ids+=get<u32>(c,32);
            d.ticks+=ticks;d.addTicks+=r.addTicks;d.repeats+=r.repeats;
            if(d.peak<raw)d.peak=raw;
            return;
        }
    }
    auto& bin=stats.bins[mode];
    ++bin.count;bin.team+=team;bin.callback+=callback;
    bin.ticks+=ticks;bin.ids+=get<u32>(c,32);bin.raw+=raw;
    bin.timed+=(raw!=0);bin.firstTicks+=firstTicks;
}
static void box(u8* c,u8* world,u8* a,u8* b,u8* ext){
    // +32 is initialized by 11A6B00 and reset inside each 11A70B0.
    // The previous size is only a dispatch hint; never trust previous IDs.
    int prev=get<int>(c,32);
    if(!sample&&!probeOn){
        if(prev<threshold)return gather::Box(base+0x11a70b0)(c,world,a,b,ext);
        return query(c,world,a,b,ext,false);
    }
    if(probing)return gather::Box(base+0x11a70b0)(c,world,a,b,ext);
    auto& s=stats;
    bool timed=sample&&prev>=threshold&&ant::select(s.seed,63);
    bool control=timed&&!(s.seed&64);
    bool selected=false;
    if(probeOn){
        // Independent of the previous candidate count and the old sampler.
        if(!s.probeSeed)s.probeSeed=0x137af539u;
        selected=ant::select(s.probeSeed,127);
        if(selected&&timed)++s.overlap;
    }
    u64 start=timed?ant::clockTicks():0;
    if(selected&&!timed)probeBox(c,world,a,b,ext,prev,(s.probeSeed&128)!=0);
    // Do not dilute the existing 1/128 control and first-add samples.
    // Never repeat the query. Exclude any legacy timed acceleration trial.
    else if(probeOn&&!timed&&(s.probeSeed&2047)==1)probeBox(c,world,a,b,ext,prev,true,Split);
    else if(probeOn&&!timed&&(s.probeSeed&4095)==2)probeBox(c,world,a,b,ext,prev,true,Team);
    else if(prev>=threshold)query(c,world,a,b,ext,control);
    else gather::Box(base+0x11a70b0)(c,world,a,b,ext);
    if(timed){
        auto n=get<u32>(c,32);
        ant::record(s.cost[n<16?0:n<256?1:2][control?0:1],start,n);
    }
    if((++s.calls&1023)==0&&GetTickCount64()-s.last>=5000)report(s);
}
static bool install(){
    Edit e[]={{site,5,(ptr)box}};
    if(!valid()||!commitEdits(e,1,valid))return false;
    if(probeOn)logline("ACTIVE SilkProbe");
    return true;
}
}
