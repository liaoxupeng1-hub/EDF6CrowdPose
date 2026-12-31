#pragma once
// Private per-dispatch scratch for held hand grenades only. No row is read
// before its native target weak lock. The dispatcher still owns all locks,
// callbacks (including mutations), cleanup, recipient order and return flags.
namespace blast98 {
using Drain=u8*(*)(u8*,u8*,u8*);
using Add=u8*(*)(u8*,u8*,ptr*);
constexpr u32 callSite=0x54301d,drain=0x543920,add=0x2822b0,gate=0x543a9b;
static bool enabled=false;

struct Count { u64 handled,declined,failed,rows,added,duplicates; };
static thread_local Count ticks{};
struct Space{
    u8* bag;u8* rows;Space* parent;unsigned mask,added,duplicates;
    uintptr_t* seen(){return reinterpret_cast<uintptr_t*>(this+1);}
};
static thread_local Space* active=nullptr;
#ifdef FIXTURE
static thread_local bool refuseScratch=false;
static thread_local u64 scratchCreated=0,scratchFreed=0;
#endif
// Save the PC range already recognized by contact98. At commit time accept
// only our own authenticated query edits over those same original bytes.
constexpr u32 first=0x542860,length=0x5432df-first;
static u8 known[length];
static bool prepared=false;
static void prepare(){
    prepared=false;
    if(!contact98::collector()||!read(base+first,known,sizeof known))return;
    prepared=contact98::collector();
}
static bool collectorOK(){
    if(!prepared||!parts97::ownSearch()||!contact98::own())return false;
    u8 now[length];if(!read(base+first,now,sizeof now))return false;
    for(int i=0;i<contact98::ownership;++i){
        const auto& e=contact98::owned[i];
        if(e.r<first||e.n>sizeof e.original||e.r-first>length-e.n||
           memcmp(now+(e.r-first),e.replacement,e.n))return false;
        memcpy(now+(e.r-first),e.original,e.n);
    }
    return !memcmp(now,known,sizeof now);
}
static bool valid(){
    // Reuse the established SwarmPerf and query ownership checks.
    return bomb97::enabled&&collectorOK()&&crowd::sig(0x349fc0,0x4f2,0x06b62a5c)
       &&crowd::sig(0x542670,0x1e1,0xf55f52d3)
       &&crowd::sig(0x542860,0x337,0xbf0190c4)
       &&crowd::sig(0x542ffc,0x2e3,0x7951f39c)
       &&crowd::sig(drain,0x372,0xc890a8dd)
       &&crowd::sig(add,0x288,0x765990e3)
       &&crowd::sig(0x107400,0xa4,0xcc1878b0)
       &&crowd::sig(0x1086c0,0x123,0xc84f8c72)
       &&crowd::sig(0x1087f0,0x1eb,0xa06ad760)
       &&crowd::sig(0x286760,0xaf,0x70e0efb3);
}
static bool localBag(u8* rows,u8* result,u8* set){
    const auto p=uintptr_t(rows);
    // R8 and RDX point into the same 349FC0 frame. Check their locations
    // before inspecting the two physical return slots below these arguments.
    if(!set||uintptr_t(set)!=p+0x6a0||uintptr_t(result)!=p+0x5d1||
       !bomb97::state.depth||bomb97::state.declined||
       get<ptr>(rows,0x3f8)!=base+0x5427c4||get<ptr>(rows,0x588)!=base+0x34a3d5)return false;
    const auto sentinel=get<u8*>(set,8);
    const auto storage=get<uintptr_t>(set,24);
    if(!sentinel||!storage||get<u32>(set,0)!=0x3f800000||get<u64>(set,16)||
       get<u64>(set,48)!=7||get<u64>(set,56)!=8||get<uintptr_t>(set,32)!=storage+128||
       get<uintptr_t>(set,40)!=storage+128||get<ptr>(sentinel,0)!=sentinel||
       get<ptr>(sentinel,8)!=sentinel)return false;
    for(unsigned i=0;i<16;i++)
        if(get<ptr>((u8*)storage,8*i)!=sentinel)return false;
    return true;
}
// In the set-miss branch of 543920, key is exactly RSP+30. Its function's
// first home slot holds the address of its original queue at key+110.
// No surrounding code can see or mutate our slots. Weak locks and callbacks
// are processed before and after each call as in the original dispatcher.
static bool mark(u8* bag,ptr,ptr* key){
    if(active&&bag==active->bag&&get<ptr>((u8*)key,0x110)==active->rows){
        auto& x=*active;
        const uintptr_t p=uintptr_t(*key);
        unsigned i=unsigned((p*0x9e3779b97f4a7c15ULL)>>32)&x.mask;
        // At most one insertion per non-null locked recipient. The native
        // loop captures its stop pointer before visiting its first row.
        // Capacity >= twice that bound, so the search must find an empty cell.
        while(const auto current=x.seen()[i]){
            if(current==p){
                ++x.duplicates;
                return true;
            }
            i=(i+1)&x.mask;
        }
        x.seen()[i]=p;
        ++x.added;
        return false;
    }
    // All other uses keep the original miss insertion, including its result
    // pair at RBP+0F. The original call site ignores the result.
    Add(base+add)(bag,(u8*)key+0xb8,key);
    return false;
}
static __attribute__((noinline)) Space* take(u8* rows,u8* flag,u8* set){
    if(!enabled||!set)return nullptr;
    auto count=get<u64>(rows,24);
    if(count<16||count>1024||count>get<u64>(rows,16)||!get<ptr>(rows,8)||!localBag(rows,flag,set)){
        if(logging&&bomb97::state.depth)++ticks.declined;
        return nullptr;
    }
    unsigned n=32;
    while(n<2*count)n*=2;
    bomb97::Environment env;env.save();
    Space* p=nullptr;
#ifdef FIXTURE
    if(!refuseScratch)
#endif
        p=(Space*)calloc(sizeof(Space)+n*sizeof(uintptr_t),1);
    env.restore();
    if(!p){
        if(logging)++ticks.failed;
        return nullptr;
    }
#ifdef FIXTURE
    ++scratchCreated;
#endif
    *p={set,rows,active,n-1,0,0};
    active=p;
    if(logging){++ticks.handled;ticks.rows+=count;}
    return p;
}
static __attribute__((noinline)) void release(Space* p){
    active=p->parent;
    if(logging){ticks.added+=p->added;ticks.duplicates+=p->duplicates;}
    bomb97::Environment env;env.save();
    free(p);env.restore();
#ifdef FIXTURE
    ++scratchFreed;
#endif
}
struct Scope {Space* s;~Scope(){if(s)release(s);}};
static u8* drive(u8* rows,u8* flag,u8* set){
    Scope scope{take(rows,flag,set)};
    return Drain(base+drain)(rows,flag,set);
}
static bool install(){
    if(!valid())return false;
    Edit p[]={{gate,22,(ptr)mark},{callSite,5,(ptr)drive}};
    // [rsp+30]=rbx; r8=&key; rcx=r15; call; test al,al; jnz 543AF9.
    // A duplicate jumps to native strong release. A new key falls through
    // directly to the original mutable pre/apply/post sequence at 543AB1.
    const u8 code[]={0x48,0x89,0x5c,0x24,0x30,0x4c,0x8d,0x44,0x24,0x30,0x4c,0x89,0xf9,
                     0,0,0,0,0,0x84,0xc0,0x75,0x48};
    static_assert(sizeof code==0x543ab1-gate && gate+sizeof code+0x48==0x543af9);
    p[0].prepared=13;
    memcpy(p[0].replacement,code,sizeof code);
    return enabled=commitEdits(p,2,valid);
}
static void report(ProbeLog& log,u64 up){
    if(!enabled||!logging||active)return;
    auto& c=ticks;
    if(!(c.handled|c.declined|c.failed))return;
    char s[240];
    snprintf(s,sizeof s,"BLAST_LEDGER tid=%lu up=%llu tables=%llu declined=%llu failed=%llu rows=%llu added=%llu duplicates=%llu",
             GetCurrentThreadId(),up,c.handled,c.declined,c.failed,c.rows,c.added,c.duplicates);
    log.line(s);c={};
}
}
