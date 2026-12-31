#pragma once
// Extra hkai role IDs for one known EDF6 x64 layout.
// An overflow ID is unique across all simultaneous AI Worlds. Retiring a role
// nulls that row but DOES NOT immediately reuse its number. Obstacles copy the
// original ID and can outlive their owner. Only a completed full World clear
// returns these IDs to the plugin, never to the game's 16-bit free stack.
namespace nav98 {
constexpr u16 stock=1024,first=stock+1,last=0x7fff,none=0xffff;
constexpr u32 slots=u32(last)-stock;
constexpr u32 table=0x80,freeData=0x2090,freeCap=0x2098,freeCount=0x20a0;
constexpr u32 setId=0xe7c60,clearWorld=0xeff70;
constexpr u32 pairTableA=0x1768a30,pairTableB=0x1768a38;
constexpr u32 probes[]={0xf1f14,0xf25cc,0xf3762,0xf380a,0xf3b39,
                        0xf14f8,0xf1526,0xf3e8a,pairTableA,pairTableB,0xef1b9,0xee78c,0x1768a08,0x1768a70};
constexpr unsigned pointCount=sizeof(probes)/sizeof(*probes);
struct Range {u32 r,n,h;};
static constexpr Range checks[]={
    {0xeef80,0xdd,0x1ca02beeu},{0xf1ef0,0x86,0x33906947u},{0xf2540,0xee,0x174ef029u},
    {0xf3740,0x82,0xafcbb2f2u},{0xf37d0,0x11a,0xbeff832du},
    {0xf3aa0,0x3b9,0xdd59beb5u},{0xf3e60,0x1da,0x325b2f63u},
    {0xf1440,0x5f7,0xc31e8afau},{0xf4160,0xb1,0x3b349476u},
    {0xe7c60,0x13,0x6deed0c5u},{0xee770,0x3d,0xea04a41au},
    {0xef180,0x7e,0xbc400f03u},{0xef5c8,0xa4,0xd9abc407u},
    {0xeff70,0x1fa,0x2581315cu}
};
static bool valid(){
    if(get<u8*>(base,pairTableA)!=base+0xf4160||get<u8*>(base,pairTableB)!=base+0xf41b0||
       get<u8*>(base,0x1768a08)!=base+0xf1440||get<u8*>(base,0x1768a70)!=base+0xf3e60)return false;
    for(auto v:checks)if(!crowd::sig(v.r,v.n,v.h))return false;
    return true;
}
using IdWriter=void(*)(u8*,u16);
using Reset=void(*)(u8*);
struct Cell {
    std::atomic<u8*> owner{nullptr},actor{nullptr};
};
static_assert(std::atomic<u8*>::is_always_lock_free && sizeof(Cell)==16 && slots==31743);
alignas(64) static Cell extra[slots];
static SRWLOCK poolLock=SRWLOCK_INIT;
static u16 returned[slots];
static u32 issued=0,available=0,active=0,highWater=0,queueFirst=0;
static std::atomic<u32> firstOverflow{};
static bool terrain=false;
static bool clocked=false;
struct Counts {
    std::atomic<u64> assigned{},extended{},retired{},cleared{},resets{},badPop{},badReturn{},full{},miss{};
    std::atomic<u32> paths{};
};
static Counts seen;
enum Access:u32 {costPath=1,edgePath=2,pairPath=4,obstaclePath=8};
static inline void count(std::atomic<u64>& field){
    if(clocked)field.fetch_add(1,std::memory_order_relaxed);
}
static inline void witness(u32 bit){
    if(clocked&&!(seen.paths.load(std::memory_order_relaxed)&bit))
        seen.paths.fetch_or(bit,std::memory_order_relaxed);
}
static inline u8** low(u8* w,u16 n){
    return reinterpret_cast<u8**>(w+table+sizeof(ptr)*n);
}
// Callers are still in the game's registration lock (World+58). The private
// lock is used only on overflow and clearing. No scene, logging, allocator,
// callback or native lock acquisition is made with the private lock held.
static u16 reserve(u8* w,u8* actor){
    AcquireSRWLockExclusive(&poolLock);
    u16 id=none;
    if(issued<slots)id=u16(first+issued++);
    else if(available){
        id=returned[queueFirst];
        if(++queueFirst==slots)queueFirst=0;
        --available;
    }
    if(id!=none){
        auto& c=extra[id-first];
        // Only the fingerprinted leaf is entered under this lock. The
        // number is written before publication, always under World+58.
        IdWriter(base+setId)(actor,id);
        c.owner.store(w,std::memory_order_release);
        c.actor.store(actor,std::memory_order_release);
        ++active;if(highWater<active)highWater=active;
    }
    ReleaseSRWLockExclusive(&poolLock);
    return id;
}
static void assign(u8* w,u8* actor){
    // Only the native low slots ever change the native count. A bad number
    // in an already damaged list may not be used for a read or write.
    auto n=get<u64>(w,freeCount);
    auto cap=get<u64>(w,freeCap);
    auto data=get<u16*>(w,freeData);
    if(n&&(!data||n>cap||n>stock)){
        count(seen.badPop);
    }else while(n){
        u16 id=data[--n];
        memcpy(w+freeCount,&n,8);
        if(!id||id>stock||__atomic_load_n(low(w,id),__ATOMIC_ACQUIRE)){
            count(seen.badPop);
            continue;
        }
        IdWriter(base+setId)(actor,id);
        __atomic_store_n(low(w,id),actor,__ATOMIC_RELEASE);
        count(seen.assigned);
        return;
    }
    const auto id=reserve(w,actor);
    // Original assignment also propagates the word to the hkai agent +18.
    // The recognized setter has no calls and never invokes user callbacks.
    if(id==none){IdWriter(base+setId)(actor,none);count(seen.full);return;}
    if(clocked){
        count(seen.extended);
        u32 empty=0;
        if(!firstOverflow.load(std::memory_order_relaxed)){
            const u32 record=u32(id)|(get<u64>(w,freeCount)==0?0x10000u:0u);
            firstOverflow.compare_exchange_strong(empty,record,std::memory_order_relaxed);
        }
    }
}
static void retire(u8* w,u8* actor){
    const auto id=get<u16>(actor,0x40);
    if(id&&id<=stock){
        if(__atomic_load_n(low(w,id),__ATOMIC_ACQUIRE)!=actor){count(seen.badReturn);return;}
        auto n=get<u64>(w,freeCount);
        auto cap=get<u64>(w,freeCap);
        auto data=get<u16*>(w,freeData);
        // EF60C reserves at least 1025 before the first registration.
        // A healthy release always has room. Never grow or overrun a
        // damaged list, and do not leave a dangling registered pointer.
        __atomic_store_n(low(w,id),static_cast<u8*>(nullptr),__ATOMIC_RELEASE);
        if(!data || n>=cap || n>=stock){count(seen.badReturn);return;}
        data[n++]=id;
        memcpy(w+freeCount,&n,8);
        return;
    }
    if(id<first||id>last){count(seen.badReturn);return;}
    auto& c=extra[id-first];
    AcquireSRWLockExclusive(&poolLock);
    const bool own=c.owner.load(std::memory_order_relaxed)==w&&c.actor.load(std::memory_order_relaxed)==actor;
    if(own){
        c.actor.store(nullptr,std::memory_order_release);
        --active;
    }
    ReleaseSRWLockExclusive(&poolLock);
    if(own)count(seen.retired);else count(seen.badReturn);
}
static void detach(u8* w){
    // Existing worlds with the same layer key can overlap. Purge strictly
    // by instance, only after the native full clear has completed.
    u32 removed=0;
    AcquireSRWLockExclusive(&poolLock);
    for(u32 i=0;i<issued;++i){
        auto& c=extra[i];
        if(c.owner.load(std::memory_order_relaxed)!=w)continue;
        if(c.actor.exchange(nullptr,std::memory_order_acq_rel)){--active;++removed;}
        c.owner.store(nullptr,std::memory_order_release);
        returned[(queueFirst+available)%slots]=u16(i+first);
        ++available;
    }
    ReleaseSRWLockExclusive(&poolLock);
    if(clocked){seen.cleared.fetch_add(removed,std::memory_order_relaxed);count(seen.resets);}
}
static void reset(u8* w){
    Reset(base+clearWorld)(w);
    detach(w);
}
// No lock or persistent pointer in a query. The native query phase keeps
// registered objects alive. An id from a different World is never borrowed.
static __attribute__((noinline)) u8* extended(u8* w,u16 id,Access path){
    if(id>=first&&id<=last){
        auto& c=extra[id-first];
        auto* a=c.actor.load(std::memory_order_acquire);
        if(a&&c.owner.load(std::memory_order_acquire)==w&&c.actor.load(std::memory_order_acquire)==a){
            witness(path);
            return a;
        }
    }
    count(seen.miss);
    return nullptr;
}
static inline u8* lookupLow(u8* w,u32 id){
    return __atomic_load_n(reinterpret_cast<u8**>(w+table)+id,__ATOMIC_ACQUIRE);
}
static __attribute__((always_inline)) inline u8* resolve(u8* w,u16 id,Access path){
    if(!w)[[unlikely]]return nullptr;
    if(u32(id)-1u<stock)[[likely]]{
        auto a=lookupLow(w,id);
        if(a)[[likely]]return a;
        count(seen.miss);
        return nullptr;
    }
    if(!id)return nullptr;
    return extended(w,id,path);
}
static u8* edge(u8* w,u32 token){return resolve(w,u16(token),edgePath);}
static u8* cost(u8* modifier,u32 material,u8* request,void* weight){
    // Full zero has no actor in stock. A missing binding retains the
    // already computed neutral terrain cost and remaining native logic.
    const u32 token=get<u32>(get<u8*>(request,8),4);
    if(!token)return nullptr;
    auto* a=resolve(get<u8*>(modifier,0x18),u16(token),costPath);
    if(a)memcpy(weight,a+0xf8+4*u32(u16(material)),4);
    return a;
}
// Common static terrain. Use the exact native material and gate readers.
// Return to the complete guarded native path for all extra features.
using Classify=u8*(*)(u8*,u8*,u32);
using NativeEdge=u8(*)(u8*,u8*);
using NativeCost=ptr(*)(u8*,float*,u8*);
static u8 simpleEdge(u8* w,u8* q){
    auto f=get<u8*>(q,0x10);
    if(get<ptr>(f,0x38))return NativeEdge(base+0xf3e60)(w,q);
    auto id=get<u32>(get<u8*>(q,8),4);
    auto a=id?resolve(w,u16(id),edgePath):nullptr;
    auto i=get<u32*>(f,0x70);
    if(i==get<u32*>(f,0x78))return 1;
    alignas(16) u8 kind[16];
    Classify(base+0xeef80)(w,kind,*i);
    if(a&&(get<u32>(a,0xe8)&8))return kind[10];
    if(!kind[10])return 0;
    if(!kind[11])return 1;
    auto h=_mm_set_ss(a?get<float>(a,0x104):0.f);
    auto lim=_mm_set_ss(get<float>(kind,4));
    u8 answer;
    asm volatile("comiss %2,%1\n\tsetae %0":"=qm"(answer):"x"(h),"x"(lim):"cc");
    return answer;
}
static ptr staticCost(u8* filter,float* out,u8* q){
    auto f=get<u8*>(q,0x10);
    if(get<ptr>(f,0x38))return NativeCost(base+0xf1440)(filter,out,q);
    auto w=get<u8*>(filter,0x18);
    const u32 tag=get<u32>(get<u8*>(q,8),4);
    auto a=tag?resolve(w,u16(tag),costPath):nullptr;
    if(a&&(get<u32>(a,0xe8)&0x600))return NativeCost(base+0xf1440)(filter,out,q);
    auto i=get<u32*>(f,0x70);
    u32 material=1;
    if(i!=get<u32*>(f,0x78)){
        alignas(16) u8 kind[16];
        Classify(base+0xeef80)(w,kind,*i);
        material=get<u16>(kind,8);
    }
    auto price=a?get<float>(a,0xf8+4*material):material==0?4.f:material==2?2.f:1.f;
    auto val=_mm_set1_ps(price),xyz=_mm_loadu_ps(reinterpret_cast<const float*>(q+0x30)),zero=_mm_setzero_ps();
    asm volatile("mulps %1,%0\n\taddps %2,%0":"+&x"(val):"x"(xyz),"x"(zero));
    _mm_storeu_ps(out,val);
    return out;
}

static inline bool accepts(const u8* a){return a&&(get<u32>(a,0xe8)&5u)==1;}
static inline u8 allowed(const u8* a,const u8* b){
    return u8((get<u32>(a,0x6c)>>(get<u32>(b,0x74)&31u))&1u);
}
static __attribute__((noinline)) u8 changedPair(u8* w,u16 i,u16 j){
    auto x=resolve(w,i,pairPath);
    auto y=resolve(w,j,pairPath);
    return accepts(x)&&accepts(y)?allowed(x,y):0;
}
static __attribute__((noinline)) u8 changedObstacle(u8* w,u16 i,u64 right){
    auto x=resolve(w,i,obstaclePath);
    if(!accepts(x))return 0;
    if(right==none)return 1;
    auto y=resolve(w,u16(right),obstaclePath);
    return accepts(y)?allowed(x,y):0;
}
static __attribute__((always_inline)) inline u8 nativePair(u8* w,u32 i,u32 j){
    auto x=lookupLow(w,i);
    auto y=lookupLow(w,j);
    if(!x||!y)[[unlikely]]{count(seen.miss);return 0;}
    if((get<u8>(x,0xe8)&5)!=1)[[unlikely]]return 0;
    if((get<u8>(y,0xe8)&5)!=1)[[unlikely]]return 0;
    return allowed(x,y);
}
static u8 pair(u8* filter,u8* a,u8* b){
    const u32 i=get<u16>(a,0x18),j=get<u16>(b,0x18);
    auto w=get<u8*>(filter,0x18);
    if(w&&((i-1u)|(j-1u))<stock)[[likely]]return nativePair(w,i,j);
    return changedPair(w,u16(i),u16(j));
}
static u8 obstacle(u8* filter,u8* a,u8* b){
    const auto left=get<u64>(a,0x18),right=get<u64>(b,0x18);
    if(left==right)[[unlikely]]return 0;
    const u32 i=u16(left),j=u16(right);
    auto w=get<u8*>(filter,0x18);
    if(w&&((i-1u)|(j-1u))<stock)[[likely]]return nativePair(w,i,j);
    return changedObstacle(w,u16(i),right);
}
// One notice per process, only from the existing reporting thread and
// outside all native locks. There is no synchronous disk operation in AI.
static inline bool noticePending(){
    if(!clocked)return false;
    const auto tag=firstOverflow.load(std::memory_order_relaxed);
    return tag!=0&&tag!=0xffffffffu;
}
static __attribute__((noinline)) void publishNotice(u64 up){
    const auto tag=firstOverflow.exchange(0xffffffffu,std::memory_order_relaxed);
    if(!tag||tag==0xffffffffu)return;
    char b[192];
    snprintf(b,sizeof b,"NAV_FIRST up=%llu id=%lu empty=%lu",up,tag&0xffffUL,(tag>>16)&1UL);
    logline(b);
}
static void report(ProbeLog& log,u64 up){
    if(!clocked)return;
    auto take=[](std::atomic<u64>& v){return v.exchange(0,std::memory_order_relaxed);};
    auto n=take(seen.assigned),x=take(seen.extended),r=take(seen.retired),c=take(seen.cleared),t=take(seen.resets),
         pop=take(seen.badPop),bad=take(seen.badReturn),f=take(seen.full),m=take(seen.miss);
    auto bits=seen.paths.exchange(0,std::memory_order_relaxed);
    AcquireSRWLockShared(&poolLock);
    const u32 live=active,held=issued-available,peak=highWater;
    ReleaseSRWLockShared(&poolLock);
    if(!(n||x||r||c||t||pop||bad||f||m||bits||held))return;
    char buf[512];
    snprintf(buf,sizeof buf,"NAV_SLOTS up=%llu native=%llu extra=%llu retire=%llu clear=%llu resets=%llu active=%lu held=%lu peak=%lu paths=%lu badPop=%llu badReturn=%llu full=%llu miss=%llu",
        up,n,x,r,c,t,live,held,peak,bits,pop,bad,f,m);
    log.line(buf);
}
// These are interior basic blocks inside existing Windows x64 frames. Every
// calling site has shadow space and stack alignment already. The two Cost
// edits leave all chained unwind saves at F150E..F1525 at their original PCs.
static void prepare(Edit& e,u32 start,u32 end,ptr handler,int call){
    e={start,end-start,handler};
    e.prepared=call;
    memset(e.replacement,0x90,sizeof e.replacement);
}
static void regSite(Edit& e,u32 start,u32 end,bool firstForm,bool remove){
    prepare(e,start,end,remove?(ptr)retire:(ptr)assign,6);
    auto d=e.replacement;
    // RCX = world (RDI for first variant, RSI for second)
    // RDX = caller's shared pointer value or still-live actor in RAX.
    d[0]=0x48;d[1]=0x89;d[2]=firstForm?0xf9:0xf1;
    d[3]=0x48;d[4]=remove?0x89:0x8b;d[5]=remove?0xc2:firstForm?0x16:0x17;
    d[11]=0xeb;d[12]=u8(e.n-13); // resume at the original unlock
}
static void plan(Edit* e){
    regSite(e[0],0xf1f14,0xf1f5c,true,false);
    regSite(e[1],0xf25cc,0xf2614,false,false);
    regSite(e[2],0xf3762,0xf37ad,true,true);
    regSite(e[3],0xf380a,0xf3855,false,true);
    regSite(e[4],0xf3b39,0xf3b7a,false,true);
    prepare(e[5],0xf14f8,0xf150e,(ptr)cost,10);
    // CostModifier, material (existing DX), request, &nativeWeight
    const u8 args[]={0x4c,0x89,0xf1,0x49,0x89,0xf8,0x4c,0x8d,0x4d,0x8b};
    memcpy(e[5].replacement,args,sizeof args);
    prepare(e[6],0xf1526,0xf153e,nullptr,24);
    // Restore RSI from result. A missing role takes the existing epilogue
    // after the chained RBX, RSI and XMM7 saves. Otherwise continue with
    // the original cost and obstacle logic for that exact agent.
    const u8 costEnd[]={0x48,0x89,0xc6,0x48,0x85,0xc0,0x0f,0x84,0,0,0,0,
                        0x48,0x8b,0x4f,0x10,0xf3,0x0f,0x10,0x7d,0x8b};
    memcpy(e[6].replacement,costEnd,sizeof costEnd);
    const int32_t jumpCost=0xf19d1-(0xf1526+12);
    memcpy(e[6].replacement+8,&jumpCost,4);
    prepare(e[7],0xf3e8a,0xf3e98,(ptr)edge,0);
    // For unbound queries the existing no-agent leg still evaluates the
    // native geometry and filtering. A live result rejoins at F3E98.
    const u8 edgeEnd[]={0x48,0x85,0xc0,0x74,u8(0xf3eb1-(0xf3e8a+10)),0x49,0x89,0xc0};
    memcpy(e[7].replacement+5,edgeEnd,sizeof edgeEnd);
    e[8]={pairTableA,8,(ptr)pair,0xf4160};
    e[9]={pairTableB,8,(ptr)obstacle,0xf41b0};
    e[10]={0xef1b9,5,(ptr)reset};
    e[11]={0xee78c,5,(ptr)reset};
    e[12]={0x1768a08,8,(ptr)staticCost,0xf1440};
    e[13]={0x1768a70,8,(ptr)simpleEdge,0xf3e60};
}
static bool install(bool sample,bool simple=true){
    if(!valid())return false;
    Edit edits[pointCount]{};
    plan(edits);
    for(unsigned i=0;i<pointCount;i++)if(edits[i].r!=probes[i])return false;
    if(!commitEdits(edits,int(simple?pointCount:pointCount-2),valid))return false;
    terrain=simple;
    clocked=sample;
    return true;
}
} // namespace nav98
