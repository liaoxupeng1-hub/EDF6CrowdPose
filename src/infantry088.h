#pragma once
// Inside foot86. Additional admission uses the live +38 dispatch, current
// registry slot AND the observed native soldier update stamp. A tag alone
// is never sufficient. Keep the 086 control classification unchanged.
namespace ai88 {
constexpr u32 firstSite=0x119912c,secondSite=0x1199306;
constexpr u32 table[]={0x17cdf28,0x17d0ff8,0x17cf5b8};
constexpr u32 method[]={0x596b50,0x580460,0x567080};
constexpr u32 offsets[]={0x488,0xcc0};
static bool enabled=false;
struct Stamp {
    u64 epoch;
    u32 tag,expected;
    u16 index;
    u8 flags,kind;
};
struct Ledger {
    Stamp entries[2048];
    u64 epoch;u32 manager,step;
    bool open,busy;
};
static thread_local Ledger book{};
struct Route {
    u64 old,trial,oldTicks,trialTicks,oldParts,trialParts,ok,used;
    u64 shape,mixed,layout,numeric,foreign,first,second,missing,mismatch,unstable,stale;
};
struct Bits {u64 n,registered;};
static thread_local Route routes[3]{};
static thread_local Bits bits[3][64]{};
static inline u32 token(const void* x){
    // Bounded, lossy bucket key. Never retain or reconstruct a pointer.
    auto v=uintptr_t(x);
    v^=v>>29;v*=0x9e3779b97f4a7c15ULL;return u32(v>>32);
}
static inline u8 flags(const u8* p){
    return u8((p[0x128]&3)|((p[0x19]&8)>>1)|(p[0x1a]&8)|
        (get<int>(p,0x338)!=-1?16:0)|(get<ptr>(p,0x340)?32:0));
}
static inline bool stable(u8 mask){
    // Exclude both forms of input, mixed/transitional control modes,
    // and disagreement between requested and applied AI registration.
    return !(mask&50u)&&((mask&12u)==0||(mask&12u)==12);
}
static inline bool live(int i){
    return get<ptr>(base,table[i]+56)==base+method[i]&&
        get<u64>(base,0x596b50)==0x5518588948c48b48ULL&&
        get<u32>(base,0x596ba1)==0x1d4881ffu&&!get<u16>(base,0x596ba5)&&
        (i!=1||(get<u32>(base,0x580460)==0x000166ebu*256u+0xe9u&&!base[0x580464]))&&
        (i!=2||(get<u64>(base,0x567080)==0x8b4820ec83485340ULL&&
        get<u32>(base,0x567089)==0x02fac2e8u&&!base[0x56708d]));
}
static bool valid(){
    return crowd::sig(0x1198fd0,17,0x71e5f6c2)&&
        crowd::sig(0x1199102,59,0x215f043c)&&crowd::sig(0x11992e5,50,0x86dfb7fe)&&
        crowd::sig(0x596b50,87,0x91621524)&&crowd::sig(0x567080,14,0xa79850bb)&&
        crowd::sig(0x580460,5,0x20422b80)&&live(0)&&live(1)&&live(2);
}
static void close(){
    if(!enabled)return;
    // Generation invalidates every slot without a per-step table walk.
    auto& l=book;l.open=false;l.manager=0;l.step=0;
}
static inline bool list(u8* sys,int which,u8*& data,u64& n){
    const unsigned at=offsets[which];
    data=get<u8*>(sys,at);n=get<u64>(sys,at+16);
    return n&&n<=65535&&n<=get<u64>(sys,at+8)&&
        !(uintptr_t(data)&7)&&range(uintptr_t(data),8*n);
}
static inline int type(const u8* vt){
    const uintptr_t x=uintptr_t(vt)-uintptr_t(base);
    return x==table[0]?0:x==table[1]?1:x==table[2]?2:-1;
}
// RCX and the original vtable are live game arguments. RBX is the exact
// current array cursor. Only time-independent integer fields are retained.
template<int Q> static __attribute__((used,noinline)) void dispatch(u8* actor,u8* tick,u8* vt,u8* cursor){
    const auto fn=get<Action>(vt,56);
    const int i=type(vt);
    if(i<0||!enabled||!tick||get<ptr>(actor,0)!=vt||!live(i)||targets::window.depth||
       (actor[0x18]&4)||actor[0x2e8])return fn(actor,tick);
    auto& l=book;auto sys=get<u8*>(base,ant::systemPtr);
    u8* data=nullptr;u64 size=0;
    if(l.busy||!sys||!list(sys,Q,data,size))return fn(actor,tick);
    auto shift=uintptr_t(cursor)-uintptr_t(data);
    if((shift&7)||shift>=8*size||get<ptr>(data,shift)!=actor)return fn(actor,tick);
    const auto m=flags(actor);
    if(!stable(m))return fn(actor,tick);
    auto step=get<u32>(sys,0xce0);auto id=token(sys);
    if(!l.open||step!=l.step||l.manager!=id){
        l.open=true;l.manager=id;l.step=step;++l.epoch;
        if(!l.epoch){for(auto& item:l.entries)item.epoch=0;++l.epoch;}
    }
    const auto key=token(actor);
    const Stamp snap{l.epoch,key,get<u32>(actor,0x1d48)+1u,u16(shift/8),m,u8(i+Q*3)};
    struct Resume {Ledger& l;~Resume(){l.busy=false;}} resume{l};
    l.busy=true;
    fn(actor,tick);
    // No actor access following a possibly destructive callback.
    if(l.open&&l.epoch==snap.epoch)l.entries[key&2047u]=snap;
}
template<int Q> static __attribute__((naked,noinline)) void entry(){
    asm volatile("mov %%rax,%%r8\n\tmov %%rbx,%%r9\n\tlea 0x40(%%rsp),%%rdx\n\tjmp %c0"::"i"(dispatch<Q>));
}
static bool install(){
    if(!valid())return false;
    Edit e[]={{firstSite,8,(ptr)entry<0>},{secondSite,8,(ptr)entry<1>}};
    return enabled=commitEdits(e,2,valid);
}
enum Decision {first,second,missing,mismatch,unstable,stale};
static inline Decision decision(u8* actor,int i,u8 mask){
    if(!stable(mask)||(actor[0x18]&4)||actor[0x2e8])return unstable;
    auto& w=targets::window;
    auto& l=book;
    if(!w.active||w.depth!=1||w.busy||!l.open||l.busy||!w.system||
       get<ptr>(base,ant::systemPtr)!=w.system||token(w.system)!=l.manager||
       get<ptr>(w.system,0x68)!=w.scene||w.step!=l.step||get<u32>(w.system,0xce0)!=w.step)return stale;
    const auto key=token(actor);
    auto& item=l.entries[key&2047u];
    if(item.epoch!=l.epoch||item.tag!=key)return missing;
    if(item.flags!=mask||item.kind%3!=i||!live(i))return mismatch;
    const int q=item.kind/3;
    u8* data=nullptr;u64 size=0;
    if(!list(w.system,q,data,size)||item.index>=size||
       get<ptr>(data,item.index*8)!=actor||get<u32>(actor,0x1d48)!=item.expected)return mismatch;
    // One credential covers at most one synchronous proxy invocation.
    item.epoch=0;
    return q?second:first;
}
static void output(ProbeLog& log,u64 up,u64 span,u64 hz){
    if(!enabled)return;
    char line[768];
    for(int i=0;i<3;i++){
        for(int k=0;k<64;k++){
            auto& v=bits[i][k];if(!v.n)continue;
            snprintf(line,sizeof line,"FOOT_BITS tid=%lu up=%llu span=%llu hz=%llu role=%d flags=%d n=%llu registered=%llu",
                    GetCurrentThreadId(),up,span,hz,i,k,v.n,v.registered);
            log.line(line);v={};
        }
        auto& r=routes[i];
        if(!(r.old+r.trial+r.missing+r.mismatch+r.unstable+r.stale))continue;
        snprintf(line,sizeof line,"FOOT_ROUTE tid=%lu up=%llu span=%llu hz=%llu role=%d old=%llu trial=%llu old_ticks=%llu trial_ticks=%llu old_parts=%llu trial_parts=%llu ok=%llu used=%llu shape=%llu mixed=%llu layout=%llu numeric=%llu foreign=%llu first=%llu second=%llu missing=%llu mismatch=%llu unstable=%llu stale=%llu",
                GetCurrentThreadId(),up,span,hz,i,r.old,r.trial,r.oldTicks,r.trialTicks,r.oldParts,r.trialParts,
                r.ok,r.used,r.shape,r.mixed,r.layout,r.numeric,r.foreign,r.first,r.second,r.missing,r.mismatch,r.unstable,r.stale);
        log.line(line);r={};
    }
}
}
