#pragma once
// Included in actorProbe. Observe the controller's existing registration call
// and post-registration virtual dispatch only. No vtable or solver edits.
// Contact count is a snapshot BEFORE checkSupport, not its inner solver input.
namespace ground87 {
constexpr u32 querySite=0x11b98c8,checkSite=0x11af79b,original=0x11af750,bodyTable=0x1ae4d28;
using Native=void(*)(u8*,u8*);
using Check=void(*)(u8*,u8*,u8*,uintptr_t);
enum :int {empty,one,few,many,unregistered,unknown,buckets};
struct Counts {u64 n,ticks,check,zero,nonzero;};
struct Scope {
    Ticket* ticket;
    u8* control;
    u8* output;
    int bin=unregistered;
    u64 ticks=0;
    bool busy=false;
};
static thread_local Scope* current=nullptr;
static thread_local Counts totals[11][buckets]{};
static bool enabled=false;
static u32 installedCall;
static inline bool known(){
    return get<ptr>(base,bodyTable+32)==base+0x11de1c0&&
        get<ptr>(base,bodyTable+40)==base+0x11de5b0&&
        get<ptr>(base,bodyTable+48)==base+0x11df0a0&&
        get<u64>(base,0x11de1c0)==0x6c894808245c8948ULL&&
        get<u64>(base,0x11de5b0)==0x57565520245c8948ULL&&
        get<u64>(base,0x11df0a0)==0x38ab8d4955dc8b4cULL;
}
static bool valid(){
    return crowd::sig(0x11b9890,96,0x81595f58)&&crowd::sig(original,137,0x8e5ef90a)&&
        crowd::sig(0x11de1c0,439,0xe6c4e40e)&&crowd::sig(0x11de5b0,64,0x2075f24f)&&
        crowd::sig(0x11df0a0,32,0x16cab532)&&known()&&
        crowd::sig(0x575bc3,19,0x87ee2b2e)&&crowd::sig(0x36844a,19,0x3e7ee040)&&
        crowd::sig(0x30e68c,44,0x35e26f69);
}
// The original instruction dispatches through the current body, which can
// change during the registration callback. Never use a previously read body.
static __attribute__((noinline)) void sampledCheck(u8* body,u8* args,u8* out,uintptr_t fourth){
    auto table=get<u8*>(body,0);
    const auto fn=get<Check>(table,32);
    auto s=current;
    if(!s||s->busy||s->output!=out||active()!=s->ticket||get<u8*>(s->control,0)!=body)
        return fn(body,args,out,fourth);
    s->bin=unknown;
    if(table!=base+bodyTable||!known())return fn(body,args,out,fourth);
    const int n=get<int>(body,0x80);
    if(n<0)return fn(body,args,out,fourth);
    s->bin=n==0?empty:n==1?one:n<=4?few:many;
    s->busy=true;
    const u64 t=ant::clockTicks();
    fn(body,args,out,fourth);
    s->ticks=ant::clockTicks()-t;
    s->busy=false;
}
static void check(u8* body,u8* args,u8* out,uintptr_t fourth){
    if(!watching.load(std::memory_order_relaxed))
        return get<Check>(get<u8*>(body,0),32)(body,args,out,fourth);
    return sampledCheck(body,args,out,fourth);
}
static inline int classify(Ticket* t,u8* ctrl){
    auto self=reinterpret_cast<u8*>(t->controller-0xe00);
    const auto address=uintptr_t(ctrl);
    if(t->slot){
        if(address+0x780!=t->controller||t->foot<0)return -1;
        return foot86::identity(self)==t->foot?t->foot:-1;
    }
    if(address==t->controller+0x1f0&&t->g==&local.bin[0][Large]&&get<ptr>(self,0)==base+0x17afee0)return 9;
    if(address+0x320==t->controller&&t->g==&local.bin[0][Other]&&get<ptr>(self,0)==base+0x17a9650)return 10;
    return -1;
}
static __attribute__((noinline)) void sampledQuery(u8* ctrl,u8* out){
    auto fn=Native(base+original);
    auto t=active();
    if(!t||current||t->inActor||t->inMotor||t->inQuery||local.depth!=1||
        uintptr_t(out)!=uintptr_t(ctrl)+0x90||get<u64>(base,original)!=0x83485718245c8948ULL||
        base[checkSite]!=0xe8||base[checkSite+5]!=0x90||get<u32>(base,checkSite+1)!=installedCall)
        return fn(ctrl,out);
    const int group=classify(t,ctrl);
    if(group<0)return fn(ctrl,out);
    Scope scope{t,ctrl,out};
    struct Clear {~Clear(){current=nullptr;}} clear;
    current=&scope;
    auto begin=ant::clockTicks();
    fn(ctrl,out);
    auto dt=ant::clockTicks()-begin;
    auto& c=totals[group][scope.bin];
    ++c.n;c.ticks+=dt;c.check+=scope.ticks;
    if(scope.bin<unregistered){if(out[1])++c.nonzero;else ++c.zero;}
}
static void query(u8* ctrl,u8* out){
    if(!watching.load(std::memory_order_relaxed))return Native(base+original)(ctrl,out);
    return sampledQuery(ctrl,out);
}
static bool install(){
    if(!valid())return false;
    Edit pair[]={{querySite,5,(ptr)query},{checkSite,6,(ptr)check}};
    if(!commitEdits(pair,2,valid))return false;
    installedCall=get<u32>(base,checkSite+1);
    enabled=true;
    return true;
}
static void output(ProbeLog& log,u64 up,u64 span,u64 hz){
    if(!enabled)return;
    char line[480];
    for(int group=0;group<11;++group)for(int i=0;i<buckets;++i){
        auto& c=totals[group][i];if(!c.n)continue;
        snprintf(line,sizeof line,"SUPPORT tid=%lu up=%llu span=%llu hz=%llu slot=%d role=%d state=%d bin=%d n=%llu ticks=%llu check_ticks=%llu zero=%llu nonzero=%llu",
            GetCurrentThreadId(),up,span,hz,group<9?40:32,group<9?group%3:group-6,group<9?group/3:3,i,
            c.n,c.ticks,c.check,c.zero,c.nonzero);
        log.line(line);c={};
    }
}
}
