#pragma once
// Included inside pieceBatch::pass83. No DLL name or guessed model identity.
// Only the owner of a matching pair of FPS filters can grant a fast path.
// Contract V1: successful owner and relay remain resident until process exit,
// and its byte has thread lifetime. No foreign relay is called by CrowdPose.
namespace bridge85 {
constexpr u32 first=0x10ff556,second=0x10ff5c1,body=0x10ff4e0;
using Query=const volatile unsigned char* (WINAPI*)(const void*) noexcept;
struct Key {u32 a,b;};
struct Binding {Key key;u8* relay;ptr hook;Query query;HMODULE ref;};
struct Thread {
    const volatile u8* guard;
    Key failed;
    bool tried,busy;
    u64 fast,protectedLists,unknown;
};
static bool enabled=false;
static std::atomic<const Binding*> ready{};
static std::atomic_flag acquiring=ATOMIC_FLAG_INIT;
static Binding binding{};
static thread_local Thread local{};
static inline bool same(Key a,Key b){return a.a==b.a&&a.b==b.b;}
static inline bool shaped(){
    return base[first]==0xe8&&base[first+5]==0x90&&base[second]==0xe8&&base[second+5]==0x90;
}
static inline Key sites(){return {get<u32>(base,first+1),get<u32>(base,second+1)};}
static inline bool relayOK(const Binding& b){
    return get<u16>(b.relay,0)==0xb848&&get<ptr>(b.relay,2)==b.hook&&get<u16>(b.relay,10)==0xe0ff;
}
static bool executable(ptr address,DWORD kind,usize n,HMODULE owner=nullptr){
    MEMORY_BASIC_INFORMATION info{};
    if(!address||VirtualQuery(address,&info,sizeof info)!=sizeof info||
       info.State!=MEM_COMMIT||info.Type!=kind||
       (info.Protect!=PAGE_EXECUTE_READ&&info.Protect!=PAGE_EXECUTE_WRITECOPY)||
       (owner&&owner!=info.AllocationBase))return false;
    return n<=info.RegionSize&&uintptr_t(address)-uintptr_t(info.BaseAddress)<=info.RegionSize-n;
}
// Called at initial setup or once after the first appearance of the filters.
// The TLS byte must never be cached globally. A competing thread stays native
// until release publication. Keep a single reference to the cooperating DLL.
static __attribute__((noinline,cold)) const Binding* discover(Key k,Thread& t,bool& contended){
    if(acquiring.test_and_set(std::memory_order_acquire)){contended=true;return nullptr;}
    struct Unlock{~Unlock(){acquiring.clear(std::memory_order_release);}} unlock;
    if(auto b=ready.load(std::memory_order_acquire))return same(k,b->key)?b:nullptr;
    auto resolve=[](u32 s,u32 off){return uintptr_t(base+s+5)+intptr_t(int32_t(off));};
    const auto address=resolve(first,k.a);
    if(address!=resolve(second,k.b))return nullptr;
    u8* relay=reinterpret_cast<u8*>(address);
    u8 raw[12];
    if(!executable(relay,MEM_PRIVATE,12)||!read(relay,raw,12)||get<u16>(raw,0)!=0xb848||
       get<u16>(raw,10)!=0xe0ff)return nullptr;
    ptr hook=get<ptr>(raw,2);
    HMODULE owner{};
    if(!executable(hook,MEM_IMAGE,1)||!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
        reinterpret_cast<LPCWSTR>(hook),&owner))return nullptr;
    const ptr entry=(ptr)GetProcAddress(owner,"EDF6FPS_ThreadDrawGuardV1");
    if(!executable(entry,MEM_IMAGE,1,owner)||!executable(hook,MEM_IMAGE,1,owner)||
       !shaped()||!same(sites(),k)||!equal(relay,raw,12)){
        FreeLibrary(owner);return nullptr;
    }
    const auto query=reinterpret_cast<Query>(entry);
    const auto active=query(hook);
    u8 state{};
    if(!active||!read(const_cast<const u8*>(active),&state,1)||!shaped()||
       !same(sites(),k)||!equal(relay,raw,12)){
        FreeLibrary(owner);return nullptr;
    }
    t.guard=active;
    binding={k,relay,hook,query,owner};
    ready.store(&binding,std::memory_order_release);
    return &binding;
}
struct Save {
    unsigned csr=_mm_getcsr();DWORD err=GetLastError();
    ~Save(){_mm_setcsr(csr);SetLastError(err);}
};
static __attribute__((noinline,cold)) bool connect(Thread& t,Key k){
    if(t.busy||(t.tried&&same(t.failed,k)))return false;
    Save save;
    t.busy=true;
    struct Reset {Thread& t;~Reset(){t.busy=false;}} reset{t};
    auto mark=[&]{t.failed=k;t.tried=true;return false;};
    auto b=ready.load(std::memory_order_acquire);
    bool contended=false;
    if(!b)b=discover(k,t,contended);
    if(!b)return contended?false:mark();
    if(!same(k,b->key)||!relayOK(*b))return mark();
    const auto active=t.guard?t.guard:b->query(b->hook);
    u8 v=0;
    if(!active||!read(const_cast<const u8*>(active),&v,1)||!shaped()||!same(sites(),k)||!relayOK(*b))return mark();
    t.guard=active;
    static std::atomic<bool> noticed{};
    if(logging&&!noticed.exchange(true,std::memory_order_relaxed))logline("BOUND DrawBridge v1");
    return true;
}
static inline bool approved(){
    if(!enabled||!shaped())return false;
    auto& t=local;const auto key=sites();
    if(!t.guard&&!connect(t,key))return false;
    auto b=ready.load(std::memory_order_acquire);
    return b&&same(key,b->key)&&relayOK(*b);
}
// A loaded-first filter changes exactly 12 of the 308 bytes. The remaining
// bytes, dependencies and original signature must still match as a whole.
static bool verifiedBody(){
    if(!approved())return false;
    u8 bytes[308];if(!read(base+body,bytes,sizeof bytes))return false;
    constexpr u8 stock[]={0x48,0x8b,0x01,0xff,0x50,0x60};
    for(u32 pos:{first,second}){
        if(memcmp(bytes+pos-body,base+pos,6)!=0)return false;
        memcpy(bytes+pos-body,stock,6);
    }
    u32 h=2166136261;
    for(auto x:bytes)h=(h^x)*16777619U;
    return h==0x04fb4ddd&&approved()&&crowd::sig(0x10ffac0,96,0x6a1da0ef)&&
           crowd::sig(0x1103fd1,5,0x208b4adc)&&crowd::sig(0x10ff4f7,5,0x79920524);
}
static void report(ProbeLog& log,u64 up){
    auto& t=local;
    if(!t.fast&&!t.protectedLists&&!t.unknown)return;
    char line[240];
    snprintf(line,sizeof line,"DRAW_GUARD tid=%lu up=%llu ordinary=%llu protected=%llu unknown=%llu",
             GetCurrentThreadId(),up,t.fast,t.protectedLists,t.unknown);
    log.line(line);
    t.fast=t.protectedLists=t.unknown=0;
}
}
