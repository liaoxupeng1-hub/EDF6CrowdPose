// A real private-image hknpWorld property lookup with test-owned storage.
// Reuse the prior native contact model for the rest of the pipeline.
#define wmain oldTest
#include "contact.cpp"
#undef wmain
namespace btest {
struct Column {
    alignas(16) u8 header[48]{};
    u32 bits[(N+31)/32]{};
    u8* value[N]{};
    void init(){
        put(header,8,bits);put(header,24,u32(N));put(header,32,value);
        memset(bits,255,sizeof bits);
    }
    void hide(unsigned i){bits[i/32]&=~(1u<<(i%32));}
} handles,owners;
static u8* secondary=havok+0x20;
static Block<176> live[N];
alignas(16) static u8 map[128];
static ptr compat[32]{};
static void insert(u16 key,u8* data){
    u32 i=__builtin_bswap32(key*0x9e3779b1u)&7;
    while(get<u16>(map,i*16)!=65535)i=(i+1)&7;
    put(map,i*16,key);put(map,i*16+8,data);
}
static void selectView(bool enabled){
    put(secondary,0,enabled?base+0x18bc9c0:(u8*)compat);
}
static void setupWorld(){
    put(secondary,0x18,live);put(secondary,0x20,u32(N));
    put(secondary,0xb8,map);put(secondary,0xc4,7u);
    memset(map,255,sizeof map);
    handles.init();owners.init();
    insert(0,owners.header);insert(0x8001,handles.header);
    // Use native +68 and +E8, with mock shape and simulation-state slots.
    for(int k:{0x10,0x18,0x70,0x80})patch(0x18bc9c0+k,iface[k/8]);
    memcpy(compat,base+0x18bc9c0,sizeof compat);
    selectView(true);
}
static void sync(Case& c){
    handles.init();owners.init();
    for(unsigned i=0;i<c.n;i++){
        auto &it=c.item[i];
        put(live[i].data,80,u32(i));live[i].data[84]=it.valid?1:0;
        handles.value[i]=it.part;owners.value[i]=it.owner;
    }
}
static void compare51(Case& c){
    std::vector<u32> input(c.ids,c.ids+c.n);
    selectView(false);c.trace.clear();step(c,hook);const auto old=c.trace;
    selectView(true);c.trace.clear();step(c,hook);
    assert(old.tested==c.trace.tested&&old.contacts==c.trace.contacts&&old.alerts==c.trace.alerts);
    assert(std::equal(input.begin(),input.end(),c.ids));
}
static void test(Case& c){
    setupWorld();initCase(c,48);sync(c);
    assert(compare(c)==48);compare51(c);
    std::mt19937 rng(5329);
    for(int t=0;t<2400;t++){
        int n=32+(rng()%512);
        initCase(c,n);
        for(int i=0;i<n;i++){
            auto& it=c.item[i];
            int r=rng()%19;
            if(r==0)it.valid=false;
            if(r==1)it.refs[2]=0;
            if(r==2)put(it.owner,0x314,-1);
            if(r==3||r==4)put(it.owner,0x314,2);
            if(r==5)put(it.owner,0,base+0x1ae1e70);
            if(r==6)put(it.owner,0,base+0x17c5140);
            if(r==7)it.owner=nullptr;
            it.close=(rng()%7)!=0;
            it.canGrab=(rng()%11)==0;
            if(i>0&&rng()%5==0)c.ids[i]=rng()%i;
        }
        std::shuffle(c.ids,c.ids+n,rng);
        sync(c);
        for(int i=0;i<n;i++){
            auto u=rng()%41;
            if(u==0)handles.hide(i);
            if(u==1)owners.hide(i);
            if(u==2)put(live[i].data,80,u32(i)|0x01000000);
            if(u==3)put(c.item[i].part,0xf0,u32(i)|0x03000000);
        }
        if(t%10==0)rel[1][1]=2;
        compare51(c);
        rel[1][1]=0;
    }
    initCase(c,4096);sync(c);
    for(int i:{0,1,7,31,32,63,64,4095}){
        c.item[i].close=false;
        owners.hide(i);
    }
    compare51(c);assert(c.trace.tests==8);
    // Same slot, new generation, same team then changed team. Native
    // iterator is replaced by a stub with an index-compatible ID here.
    initCase(c,64);sync(c);put(live[11].data,80,0x0100000bu);
    compare51(c);assert(c.trace.tests==1);
    put(live[11].data,80,11u);put(objectFor(11),0x314,2);
    compare51(c);assert(c.trace.tests==1);
    put(objectFor(11),0x314,1);compare51(c);assert(!c.trace.tests);
    puts("PASS AntBatch vs 0.5.1: 2400 randomized lists, matching kept IDs, 4096 boundary, property bits, stale generation, team changes, grab order");
}
static void performance(Case& c){
    c.timing=true;
    for(int n:{32,64,256,768,2048,4096}){
        initCase(c,n);
        for(int i=0;i<n;i++){
            if(i%47==0)put(objectFor(i),0x314,2);
            c.item[i].close=i%3!=0;
        }
        sync(c);
        int reps=std::max(16,131072/n);
        double t[2][13]{};
        for(int round=0;round<13;round++)for(int j=0;j<2;j++){
            int k=(round+j)%2;selectView(k);
            auto start=std::chrono::steady_clock::now();
            for(int a=0;a<reps;a++)step(c,hook);
            t[k][round]=std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-start).count()/reps;
        }
        for(auto &series:t)std::sort(series,series+13);
        printf("AntBatch n=%d median us/query 0.5.1=%.3f 0.5.2=%.3f\n",n,t[0][6],t[1][6]);
    }
    c.timing=false;
}
}
#ifndef REUSE_BATCH
int wmain(int argc,wchar_t** argv){
    setvbuf(stdout,nullptr,_IONBF,0);assert(argc==2);process=GetCurrentProcess();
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
    auto obj=std::make_unique<Case>();btest::test(*obj);btest::performance(*obj);
    return 0;
}
#endif
