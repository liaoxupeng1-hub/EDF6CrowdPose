// Local image only. Retain native 6CA190, 108310, 11AD2E0, 108200,
// their native result vector, class conversion, team check and exit order.
// Stand in for broadphase, narrow-phase geometry, body properties and grab.
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-variable"
#include "../src/loader.h"
#pragma GCC diagnostic pop
#include <cassert>
#include <vector>
#include <array>
#include <random>
#include <chrono>
#include <algorithm>
#include <thread>
#include <memory>
using Step=void(*)(u8*,u8*,u8*,u8*,u8*);
using Collect=void(*)(u8*,u8*,u8*,u32*,u32);
using Cast=ptr(*)(ptr,int,ptr,ptr,int);
static bool realCast;
template<class T> static T bridge(u32 r){return reinterpret_cast<T>(base+r+5+get<int>(base,r+1));}
template<class T> static void put(u8* p,u32 k,T val){memcpy(p+k,&val,sizeof val);}
template<class T> static void patch(u32 k,T val){
    DWORD o,tmp;u8* dst=base+k;
    assert(VirtualProtect(dst,sizeof val,PAGE_EXECUTE_READWRITE,&o));
    memcpy(dst,&val,sizeof val);assert(FlushInstructionCache(process,dst,sizeof val));
    assert(VirtualProtect(dst,sizeof val,o,&tmp));
}
static void replace(u32 r,ptr fn){
    std::array<u8,14> j; jump(j.data(),fn);patch(r,j);
}
template<int n> struct alignas(16) Block{u8 data[n];};
static constexpr int N=4098;
struct Object {
    Block<0x400> state;
    Block<0x110> body;
    u8* part;
    u8* owner;
    int refs[4];
    bool close,canGrab,valid;
};
struct Trace{
    int alerts=0,grabs=0,tests=0;
    std::vector<u32> contacts;
    std::vector<u32> tested;
    void clear(){alerts=grabs=tests=0;contacts.clear();tested.clear();}
};
struct Case {
    u8 self[0x2000]{},pos[32]{};
    Object item[N]{};
    u32 ids[N]{},n=0;
    bool timing=false;
    Trace trace;
};
static thread_local Case* current;
static u8 systemData[0x100]{},havok[0x600]{},teams[0x60]{},rows[56*4]{};
static u8* world=systemData+16;
static int rel[4][4]{};
static ptr iface[32]{};
static Step hook;
static Collect gather;
static u8 before[5],after[5];
static u8* objectFor(u32 id){return current->item[id%N].state.data;}
static int valid(ptr,u32 id){return int(current->item[id%N].valid);}
static ptr property(ptr,u32 id,u32 kind,u32 size){
    assert(size==8);
    auto &slot=current->item[id%N];
    if(kind==0x8001)return &slot.part;
    assert(!kind);return &slot.owner;
}
static ptr lookup(ptr,u32 id){return &current->item[id%N];}
static ptr nullSlot(ptr){return nullptr;}
static int enabled(ptr,u32){return 1;}
static void none(){}
static void box(ptr,u8* w,ptr,ptr,ptr){assert(w==world);}
static void narrow(ptr,u8* collector,ptr,Object** info,int n){
    auto& t=current->trace;
    assert(n==1);
    const auto item=*info;
    ++t.tests;
    if(!current->timing)t.tested.push_back(u32(item-current->item));
    if(item->close)put(collector,12,1);
}
static bool grab(ptr,u8* owner,u8* part,int){
    auto& t=current->trace;
    int i=int((uintptr_t(part)-uintptr_t(current->item[0].body.data))/sizeof(Object));
    assert(unsigned(i)<N && current->item[i].owner==owner);
    if(!current->timing)t.contacts.push_back(i);
    ++t.grabs;
    return current->item[i].canGrab;
}
static void action(ptr,ptr,ptr){++current->trace.alerts;}
static ptr fakeCast(ptr o,int,ptr,ptr,int){return get<ptr>((u8*)o,0)==base+0x1ae1e70?nullptr:o;}
static void initialize(){
    put(systemData,16+0x58,havok);
    put(havok,0x20,iface);
    iface[0x10/8]=(ptr)nullSlot;iface[0x18/8]=(ptr)nullSlot;
    iface[0x68/8]=(ptr)valid;iface[0x70/8]=(ptr)enabled;iface[0x80/8]=(ptr)lookup;
    iface[0xe8/8]=(ptr)property;
    put(teams,0x38,rows);put(teams,0x48,u64(4));
    for(int i=0;i<4;i++){
        put(rows,56*i+0x18,rel[i]);put(rows,56*i+0x28,u64(4));
        for(int j=0;j<4;j++)rel[i][j]=i==j?0:2;
    }
    patch(0x20b2958,systemData);patch(0x20b2978,teams);
    patch(0x1756300,&malloc);patch(0x17562d0,&free);
    auto crt=LoadLibraryExW(L"vcruntime140.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
    auto sym=crt?GetProcAddress(crt,"__RTDynamicCast"):nullptr;
    Cast castFn=fakeCast;
    if(sym){memcpy(&castFn,&sym,8);realCast=true;}
    patch(0x1756098,castFn);
    replace(0x11b2390,(ptr)none);replace(0x11a70b0,(ptr)box);
    replace(0x11aa270,(ptr)narrow);replace(0x6c92f0,(ptr)grab);
    replace(0x7b4510,(ptr)none);
    printf("RTTI: %s\n",realCast?"system __RTDynamicCast":"mock cast (runtime unavailable)");
}
static void initCase(Case& c,int n){
    current=&c; c.n=n;
    auto self=c.self;auto ctrl=self+0x18a0;
    put(self,0,base+0x17bb798);put(self,0x28,self);
    put(self,0x30,self+0x100);put(self,0x108,3);put(self,0x314,1);
    put(ctrl,0x168,self);put(ctrl,0x78,c.item[0].body.data);
    put(ctrl,0xc8,c.ids);put(ctrl,0xd0,u32(n));
    put(ctrl,0x170,u32(11));put(ctrl,0x160,8.f);put(ctrl,0x2a8,action);
    for(int j=0;j<n;j++){
        c.ids[j]=j;
        auto &x=c.item[j];
        x.owner=x.state.data;x.part=x.body.data;
        x.refs[2]=2;x.valid=true;x.close=true;x.canGrab=false;
        put(x.state.data,0,base+0x17bb798);put(x.state.data,0x314,1);
        put(x.state.data,0x28,x.state.data);put(x.state.data,0x30,x.refs);
        x.state.data[0x2e8]=0;x.state.data[0x128]=0;
        put(x.body.data,0x100,world);put(x.body.data,0xf0,u32(j));
    }
}
static void step(Case& c,Step fn){
    fn(c.self+0x18a0,c.pos,c.pos,c.pos,c.pos);
}
static void setQuery(bool optimized){
    auto &v=optimized?after:before;
    DWORD old,tmp;
    assert(VirtualProtect(base+0x6ca4af,5,PAGE_EXECUTE_READWRITE,&old));
    memcpy(base+0x6ca4af,v,5);assert(FlushInstructionCache(process,base+0x6ca4af,5));
    assert(VirtualProtect(base+0x6ca4af,5,old,&tmp));
}
static int compare(Case& c,bool noSkip=false){
    auto &t=c.trace;t.clear();
    std::vector<u32> saved(c.ids,c.ids+c.n);
    setQuery(false);step(c,Step(base+0x6ca190));auto prior=t;
    assert(prior.tests==int(c.n));
    setQuery(true);t.clear();step(c,hook);
    assert(prior.grabs==t.grabs&&prior.contacts==t.contacts&&prior.alerts==t.alerts);
    assert(t.tests<=prior.tests&&(!noSkip||prior.tested==t.tested));
    assert(std::is_sorted(t.tested.begin(),t.tested.end())||std::is_sorted(saved.begin(),saved.end())==false);
    assert(std::equal(saved.begin(),saved.end(),c.ids));
    return prior.tests-t.tests;
}
static void checks(Case& c){
    initCase(c,24);
    assert(compare(c)==24);
    printf("PASS all-ally 24 to 0, native output initialization\n");
    rel[1][1]=2;compare(c,true);rel[1][1]=3;compare(c,true);rel[1][1]=0;
    put(c.self,0x314,-1);compare(c,true);put(c.self,0x314,1);
    put(c.self,0,base+0x17c5140);compare(c,true);put(c.self,0,base+0x17bb798);
    put(teams,0x48,u64(1));compare(c,true);put(teams,0x48,u64(4));
    put(rows,56+0x28,u64(1));compare(c,true);put(rows,56+0x28,u64(4));
    for(int n:{0,1,8,15,16,128,4096,4097}){
        initCase(c,n);assert(compare(c)==((n>=16&&n<=4096)?n:0));
    }
    initCase(c,64);
    for(int i=0;i<64;i++)put(objectFor(i),0x314,2);
    compare(c,true);
    initCase(c,32);
    put(objectFor(0),0,base+0x1ae1e70);
    put(objectFor(1),0,base+0x17c5140);
    put(objectFor(2),0x314,-1);
    put(objectFor(3),0x314,2);objectFor(3)[0x128]=1;
    c.item[4].refs[2]=0;objectFor(5)[0x2e8]=1;
    c.item[6].valid=false;c.item[7].owner=nullptr;
    put(c.item[9].body.data,0xf0,u32(0x01000009));
    put(c.item[10].body.data,0x100,systemData);c.item[10].close=false;
    put(objectFor(11),0x314,2);c.item[11].canGrab=true;
    put(objectFor(12),0x314,2);c.item[12].canGrab=true;
    std::swap(c.ids[0],c.ids[8]);
    assert(compare(c)==20);
    assert(c.trace.contacts==std::vector<u32>({2,11})&&c.trace.alerts==1);
    puts("PASS same-team hostility, sentinel, props, other unit, lifetime, body generation, bounds, first successful grab");
    // Without the outer ant call, even a valid list must not be filtered.
    alignas(16) u8 shape[32]{},out[32]{};
    c.trace.clear();gather(world,out,shape,c.ids,c.n);
    assert(c.trace.tests==32);
    reinterpret_cast<void(*)(u8*)>(base+0x108640)(out);
    std::mt19937 gen(6103);
    u64 raw=0,skips=0;
    for(int it=0;it<2400;it++){
        const int n=16+gen()%349;initCase(c,n);
        for(int j=0;j<n;j++){
            int type=gen()%12;
            auto &x=c.item[j];
            if(type==0)put(x.owner,0,base+0x1ae1e70);
            if(type==1)put(x.owner,0,base+0x17c5140);
            if(type==2)put(x.owner,0x314,-1);
            if(type==3||type==4||type==5)put(x.owner,0x314,2);
            if(type==6)x.valid=false;
            if(type==7)x.refs[2]=0;
            x.canGrab=!(gen()%13);x.close=bool(gen()%3);
            x.state.data[0x128]=(gen()%9==0);
            if(j&&gen()%6==0)c.ids[j]=gen()%j;
        }
        std::shuffle(c.ids,c.ids+n,gen);
        skips+=compare(c);raw+=n;
    }
    assert(skips>0);
    printf("PASS 2400 shuffled batches, %llu raw candidates, %llu fewer test calls, exact target/part sequence and outcomes\n",raw,skips);
}
static void parallel(){
    std::vector<std::thread> ts;
    for(int i=0;i<4;i++)ts.emplace_back([i]{
        auto obj=std::make_unique<Case>();auto &c=*obj;initCase(c,96+i);
        put(objectFor(46+i),0x314,2);c.item[46+i].canGrab=true;
        for(int j=0;j<300;j++){
            c.trace.clear();step(c,hook);
            assert(c.trace.tests==1&&c.trace.alerts==1&&c.trace.contacts==std::vector<u32>{u32(46+i)});
        }
    });
    for(auto &t:ts)t.join();
    puts("PASS 4 isolated caller threads x 300 steps, no shared candidate storage");
}
static void bench(Case& c){
    c.timing=true;
    for(int n:{16,64,256,1024})for(int percent:{0,50,95}){
        initCase(c,n);
        for(int i=0;i<n;i++){
            if((i*37)%100>=percent)put(objectFor(i),0x314,2);
            c.item[i].close=(i%3)!=1;
        }
        double times[2][9]{};
        int loops=32768/n;
        for(int t=0;t<9;t++)for(int v=0;v<2;v++){
            int opt=(t+v)%2;setQuery(opt);
            auto fn=opt?hook:Step(base+0x6ca190);
            auto start=std::chrono::steady_clock::now();
            for(int j=0;j<loops;j++)step(c,fn);
            times[opt][t]=std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-start).count()/loops;
        }
        for(auto &series:times)std::sort(series,series+9);
        printf("Synthetic contact n=%d ally~%d%% median us/query old=%.3f new=%.3f\n",n,percent,times[0][4],times[1][4]);
    }
    c.timing=false;setQuery(true);
}
static void measured(Case& c){
    u32 unchanged=0,reduced=0;
    for(int n:{32,88,300}){
        initCase(c,n);
        put(objectFor(7),0x314,2);c.item[7].canGrab=true;
        for(int j=0;j<2048;j++){
            c.trace.clear();step(c,hook);
            assert(c.trace.contacts==std::vector<u32>{7}&&c.trace.alerts==1);
            if(c.trace.tests==n)unchanged++;else{assert(c.trace.tests==1);reduced++;}
        }
    }
    assert(unchanged&&reduced);
    Sleep(5100);
    for(int i=0;i<256;i++){c.trace.clear();step(c,hook);}
    printf("PASS sampled path %lu native, %lu reduced; no double outcomes or missing target\n",unchanged,reduced);
}
static void splitCosts(Case& c){
    initCase(c,32);
    std::array<u8,14> saved{};
    memcpy(saved.data(),base+0x6ca190,saved.size());
    // First exercise the outer scope without a call to collect, then with
    // an empty list, then with one successful grab on each of 4096 calls.
    replace(0x6ca190,(ptr)none);
    for(unsigned i=0;i<4096;++i)step(c,hook);
    patch(0x6ca190,saved);
    initCase(c,0);
    for(unsigned i=0;i<4096;++i)step(c,hook);
    initCase(c,32);
    put(objectFor(7),0x314,2);c.item[7].canGrab=true;
    for(unsigned i=0;i<4096;++i){
        c.trace.clear();step(c,hook);
        assert(c.trace.contacts==std::vector<u32>{7}&&c.trace.alerts==1);
    }
    Sleep(5100);
    for(unsigned i=0;i<256;++i){c.trace.clear();step(c,hook);}
    puts("PASS controller with no query, empty query and one successful contact");
}
static void fault(Case& c){
    initCase(c,64);
    auto noAccess=VirtualAlloc(nullptr,4096,MEM_COMMIT|MEM_RESERVE,PAGE_NOACCESS);
    assert(noAccess);c.item[17].owner=(u8*)noAccess;c.item[17].close=false;
    compare(c,true);
    assert(VirtualFree(noAccess,0,MEM_RELEASE));
    initCase(c,64);compare(c,true);
    puts("PASS unreadable speculative owner -> full native query and latched fallback");
}
int wmain(int argc,wchar_t** argv){
    setvbuf(stdout,nullptr,_IONBF,0);
    process=GetCurrentProcess();assert(argc==2||argc==3);
    if(argc==2)assert(WritePrivateProfileStringW(L"CrowdPose",L"Logging",L"0",L".\\build\\smoke.ini"));
    assert(loadImage((u8*)LoadLibraryExW(argv[1],nullptr,DONT_RESOLVE_DLL_REFERENCES)));
    memcpy(before,base+0x6ca4af,5);
    HMODULE module=LoadLibraryW(L"build\\smoke.dll");assert(module);
    auto address=GetProcAddress(module,"EML6_Load");bool (*load)(PluginInfo*);
    memcpy(&load,&address,8);PluginInfo ver{};
    assert(load&&load(&ver)&&ver.pluginVersion==0x900090000ULL);
    memcpy(after,base+0x6ca4af,5);
    hook=bridge<Step>(0x40b1cd);gather=bridge<Collect>(0x6ca4af);
    assert(hook!=Step(base+0x6ca190)&&gather!=Collect(base+0x108310));
    initialize();
    auto obj=std::make_unique<Case>();
    if(argc==3&&!wcscmp(argv[2],L"split"))splitCosts(*obj);
    else if(argc==3)measured(*obj);
    else {checks(*obj);parallel();bench(*obj);fault(*obj);}
    return 0;
}
