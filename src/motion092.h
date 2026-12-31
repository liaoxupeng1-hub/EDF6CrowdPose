#pragma once
// Full motion only. The caller owns the small buffer across the native query,
// ID consumption, callbacks and cleanup. Nothing stores a TLS pointer to it.
namespace motion92 {
constexpr u32 task=0xe81f2d,cast=0xec23f6,move=0xec1480,query=0xe4d480;
using Move=void(*)(u8*,u32,u8*);
using Query=void(*)(u8*,u8*,u8*);
struct Range {u32 start,end;u64 digest;};
static bool valid(){
    static constexpr Range code[]={
        {0xe81d40,0xe82093,0x1504841ab129902aULL},{move,0xec544f,0x1dc1494a11e5a08eULL},
        {query,0xe4d5cd,0xecf41063653b622cULL},{0x16060a0,0x16062f9,0xebbd70c42becb389ULL},
        {0x15fba80,0x15fbfe4,0x75b3413d9c41e746ULL},{0x1605dc0,0x1605ead,0x3b228a7c11065113ULL},
        {0x107320,0x1073a2,0x71fc12b2e67413aaULL},{0x97c890,0x97ca40,0xaf0c7232db96b08dULL},
        {0x97b150,0x97b1f3,0xd2ded69d30d3b9aULL}
    };
    u8 block[1024];
    for(const auto& r:code){
        if(!imageRange(r.start,r.end-r.start))return false;
        u64 h=0xcbf29ce484222325ULL;
        for(u32 j=r.start;j<r.end;){
            const u32 len=r.end-j>sizeof block?u32(sizeof block):r.end-j;
            if(!read(base+j,block,len))return false;
            for(u32 k=0;k<len;k++)h=(h^block[k])*0x100000001b3ULL;
            j+=len;
        }
        if(h!=r.digest)return false;
    }
    u8* a=nullptr;u8* b=nullptr;
    return read(base+0x18c20e8,&a,8)&&a==base+0xe81d40&&
           read(base+0x1c214c8,&b,8)&&b==base+0x16060a0;
}
static bool scratch=false,probe=false;
static std::atomic<bool> ready{false};
static u32 entry[2];
static inline bool owns(){
    return ready.load(std::memory_order_acquire)&&base[task]==0xe8&&base[cast]==0xe8&&
           get<u32>(base,task+1)==entry[0]&&get<u32>(base,cast+1)==entry[1]&&
           get<u8*>(base,0x18c20e8)==base+0xe81d40&&get<u8*>(base,0x1c214c8)==base+0x16060a0;
}
// Only a sampled motion updates a local histogram. No allocation, output,
// per-candidate clock or second simulation on a worker.
struct Sample {
    u32 lookups,badOwner,badHead,badWorld,borrow,heap,bins[6];
    u64 qtime;
};
struct alignas(16) Frame {
    u32 space[32];
    u8 *job,*input;
    u32 id;
    bool use;
    Sample* sample;
};
struct Stats {
    u64 n,any,ticks,peak,withTicks,queries,owner,head,world,borrow,heap,bins[6],qtime;
};
struct alignas(64) Slot {
    std::atomic<bool> busy{false};
    std::atomic<u32> tid{0};
    std::atomic<u64> calls{0},lost{0};
    u64 previous,previousLost;
    Stats rows[3][3];
};
static Slot slots[64]{};
static std::atomic<u32> nextSlot{0};
static std::atomic<u64> excess{0};
static thread_local Slot* current=nullptr;
static thread_local u32 rng=0;
static __attribute__((noinline)) Slot* acquireSlot(){
    u32 index=nextSlot.fetch_add(1);
    if(index>=64)return nullptr;
    auto p=slots+index;
    p->tid.store(GetCurrentThreadId());
    current=p;
    return p;
}
static inline void bump(std::atomic<u64>& n){n.store(n.load(std::memory_order_relaxed)+1,std::memory_order_relaxed);}
static void collect(Slot& s,unsigned arm,unsigned phase,const Sample& a,u64 elapsed){
    if(s.busy.exchange(true,std::memory_order_acquire)){bump(s.lost);return;}
    auto& r=s.rows[phase][arm];
    ++r.n;r.ticks+=elapsed;
    if(elapsed>r.peak)r.peak=elapsed;
    r.queries+=a.lookups;r.qtime+=a.qtime;
    r.owner+=a.badOwner;r.head+=a.badHead;r.world+=a.badWorld;
    r.borrow+=a.borrow;r.heap+=a.heap;
    if(a.lookups){++r.any;r.withTicks+=elapsed;}
    for(unsigned i=0;i<6;i++)r.bins[i]+=a.bins[i];
    s.busy.store(false,std::memory_order_release);
}
static u64 stamp,frequency;
static __attribute__((noinline)) void flush(u64 now){
    const auto span=now-stamp;stamp=now;
    char b[720];ProbeLog log;
    u64 calls=0,lost=0,reported=0;
    for(auto& s:slots){
        auto tid=s.tid.load();
        if(!tid||s.busy.exchange(true,std::memory_order_acquire))continue;
        Stats copy[3][3];
        memcpy(copy,s.rows,sizeof copy);memset(s.rows,0,sizeof s.rows);
        const auto count=s.calls.load(),drop=s.lost.load();
        calls+=count-s.previous;lost+=drop-s.previousLost;s.previous=count;s.previousLost=drop;
        s.busy.store(false,std::memory_order_release);
        for(unsigned i=0;i<3;i++)for(unsigned j=0;j<3;j++){
            const auto& x=copy[i][j];if(!x.n)continue;
            reported+=x.n;
            snprintf(b,sizeof b,"MOTION_ID tid=%lu up=%llu span=%llu hz=%llu phase=%u arm=%u n=%llu any=%llu ticks=%llu peak=%llu with_ticks=%llu queries=%llu q_ticks=%llu owner=%llu head=%llu world=%llu borrow=%llu heap=%llu b0=%llu b1=%llu b2=%llu b3=%llu b4=%llu b5=%llu",
                tid,now,span,frequency,i,j,x.n,x.any,x.ticks,x.peak,x.withTicks,x.queries,x.qtime,x.owner,x.head,x.world,x.borrow,x.heap,x.bins[0],x.bins[1],x.bins[2],x.bins[3],x.bins[4],x.bins[5]);
            log.line(b);
        }
    }
    snprintf(b,sizeof b,"MOTION_WINDOW tid=%lu up=%llu span=%llu hz=%llu calls=%llu timed=%llu lost=%llu excess=%llu",
             GetCurrentThreadId(),now,span,frequency,calls,reported,lost,excess.exchange(0));
    log.line(b);
}
// Only the outer StepTargets owner drains the bounded worker slots.
static inline void poll(){
    if(!probe)return;
    const auto now=GetTickCount64();
    if(!stamp){stamp=now;return;}
    if(now-stamp>=5000){const auto e=GetLastError();const auto m=_mm_getcsr();
        flush(now);_mm_setcsr(m);SetLastError(e);}
}
// Windows x64. The game uses S+8, S+16 and S+24 to save nonvolatiles.
// S+40 holds the fifth argument outside its shadow space. The tagged return
// distinguishes the other, synchronous EC1480 caller even in a nested motion.
extern "C" {
Move cp92move=nullptr;
void cp92invoke(u8*,u32,u8*,Frame*);
void cp92entry(u8*,u8*,u8*);
void cp92returned();
}
asm(
".text\n"
".p2align 4\n"
".seh_proc cp92invoke\n"
"cp92invoke:\n"
"subq $40,%rsp\n.seh_stackalloc 40\n.seh_endprologue\n"
"movq %r9,32(%rsp)\ncall *cp92move(%rip)\n"
"cp92returned:\naddq $40,%rsp\nret\n.seh_endproc\n"
".p2align 4\ncp92entry:\nmovq %rsp,%r9\njmp cp92query\n"
);
static inline Frame* owner(const u8* stack){
    uintptr_t hi;
    asm volatile("movq %%gs:8,%0":"=r"(hi));
    const uintptr_t p=uintptr_t(stack);
    if(p+0x3670>hi||get<u8*>(stack,0)!=base+cast+5||get<ptr>(stack,0x3640)!=(ptr)cp92returned)return nullptr;
    const auto addr=get<uintptr_t>(stack,0x3668);
    if((addr&15)||addr<p+0x3670||addr>hi-sizeof(Frame))return nullptr;
    return reinterpret_cast<Frame*>(addr);
}
extern "C" __attribute__((noinline,used)) void cp92query(u8* world,u8* q,u8* head,const u8* stack){
    const auto raw=Query(base+query);
    Frame* f=owner(stack);
    if(!f)return raw(world,q,head);
    Sample* a=f->sample;
    const auto t=a?ant::clockTicks():0;
    if(a)++a->lookups;
    const auto addr=((uintptr_t(stack)+0x98)&~uintptr_t(31))+0x78;
    if(!owns()||uintptr_t(head)!=addr||uintptr_t(q)!=addr+0x3f8||
       get<ptr>(head,0x9f8)!=f->input||get<ptr>(head,0xa00)!=f->job||get<u32>(head,0xa08)!=f->id){
        if(a)++a->badOwner;
        return raw(world,q,head);
    }
    if(get<ptr>(head,0)||get<u64>(head,8)!=0x8000000000000000ULL){
        if(a)++a->badHead;
        return raw(world,q,head);
    }
    const u8* broad;
    if(!world||!f->job||get<uintptr_t>(f->job,8)+32!=uintptr_t(world)||
       get<ptr>(world,0)!=base+0x18bc9c0||!(broad=get<u8*>(world,0x4c0))||
       get<ptr>(broad,0)!=base+0x1c21450){
        if(a)++a->badWorld;
        return raw(world,q,head);
    }
    if(f->use){
        u32* buf=f->space;const u32 cap=0x80000020u;
        memcpy(head,&buf,8);memcpy(head+12,&cap,4);
    }
    raw(world,q,head);
    // Do not undo the header here. Native iteration and cleanup follow the call.
    if(a){
        a->qtime+=ant::clockTicks()-t;
        const auto n=get<u32>(head,8);
        ++a->bins[n==0?0:n<=8?1:n<=16?2:n<=32?3:n<=64?4:5];
        a->borrow+=f->use;
        a->heap+=(get<u32>(head,12)&0x80000000u)==0;
    }
}
static __attribute__((noinline)) void outer(u8* job,u32 id,u8* input){
    if(__builtin_return_address(0)!=base+task+5||!owns())return cp92move(job,id,input);
    Frame f;f.job=job;f.id=id;f.input=input;f.use=scratch;f.sample=nullptr;
    if(!probe)return cp92invoke(job,id,input,&f);
    auto slot=current?current:acquireSlot();
    if(!slot){excess.fetch_add(1,std::memory_order_relaxed);return cp92move(job,id,input);}
    bump(slot->calls);
    if(!rng)rng=GetCurrentThreadId()|1u;
    const bool timed=ant::select(rng,15);
    const unsigned arm=(rng&16u)?2u:unsigned((rng>>5)&1u);
    f.use=scratch&&arm==2;
    if(!timed)return cp92invoke(job,id,input,&f);
    Sample a{};f.sample=&a;
    auto phase=phase92::overlap();
    const auto start=ant::clockTicks();
    cp92invoke(job,id,input,&f);
    const auto dt=ant::clockTicks()-start;
    collect(*slot,arm,phase,a,dt);
}
static bool install(bool enable,bool observe){
    LARGE_INTEGER hz{};
    if(!(enable||observe)||!valid()||!QueryPerformanceFrequency(&hz)||hz.QuadPart<=0)return false;
    frequency=u64(hz.QuadPart);
    cp92move=Move(base+move);
    Edit edits[]={{task,5,(ptr)outer},{cast,5,(ptr)cp92entry}};
    if(!commitEdits(edits,2,valid))return false;
    entry[0]=get<u32>(edits[0].replacement,1);
    entry[1]=get<u32>(edits[1].replacement,1);
    scratch=enable;probe=observe;
    ready.store(true,std::memory_order_release);
    return true;
}
}
