#define REUSE_BATCH
#include "batch.cpp"
namespace gtest {
using namespace btest;
using BoxQuery=void(*)(u8*,u8*,u8*,u8*,u8*);
using Dispatch=void(*)(u8*,ptr,ptr,u8*);
static Column groupColumn;
static Block<176> links[N],roots[256],sentinels[256];
static u32 groups;
static u8* makeShape(u8* dst){put(dst,0,ptr(nullptr));return dst;}
static void sweep(ptr,u8* request,ptr,ptr,ptr){
    auto cb=get<u8*>(request,8);
    assert(get<u8*>(cb,0)==base+0x1ae2b08);
    auto fn=get<Dispatch>(base,0x1ae2b08+0x30);
    for(u32 j=0;j<groups;j++)fn(cb,nullptr,nullptr,live[j].data);
}
static void setup(Case& c,u32 population,u32 parts){
    groups=population;
    assert(groups<=256&&groups*(parts+1)<=N);
    initCase(c,groups*(parts+1));
    groupColumn.init();
    for(unsigned j=0;j<N;j++)groupColumn.value[j]=nullptr;
    for(unsigned g=0;g<groups;g++){
        auto head=sentinels[g].data;auto root=roots[g].data;
        groupColumn.value[g]=root;
        put(root,160,head);
        auto begin=groups+g*parts;
        put(head,0,links[begin].data);
        for(unsigned i=0;i<parts;i++){
            auto& part=links[begin+i];
            put(part.data,0,i+1==parts?head:links[begin+i+1].data);
            put(part.data,16,c.item[begin+i].part);
            part.data[160]=1;
        }
    }
    auto collector=c.self+0x1950;
    put(collector,0,base+0x1768f40);put(collector,8,ptr(nullptr));
    put(collector,16,11u);put(collector,24,c.ids);put(collector,32,0u);
    put(collector,36,u32(0x80000000u|N));collector[40]=0;collector[41]=1;
    put(collector,48,c.self);collector[56]=0;put(collector,128,ptr(nullptr));
    btest::sync(c);
}
static u32 run(Case& c,bool fast){
    c.trace.clear();step(c,fast?hook:Step(base+0x6ca190));
    auto collector=c.self+0x1950;
    assert(get<ptr>(collector,0)==base+0x1768f40&&!get<ptr>(collector,8));
    return get<u32>(collector,32);
}
static void compareGroups(Case& c){
    auto n=run(c,false);
    auto prior=c.trace;
    std::vector<u32> original(c.ids,c.ids+n);
    auto m=run(c,true);
    assert(m<=n&&prior.contacts==c.trace.contacts&&prior.alerts==c.trace.alerts);
    assert(std::is_sorted(c.ids,c.ids+m));
    assert(std::includes(original.begin(),original.end(),c.ids,c.ids+m));
    for(auto id:original)if(!std::binary_search(c.ids,c.ids+m,id)){
        auto a=c.item[id].owner;
        assert(a && get<ptr>(a,0)==base+0x17bb798 && get<int>(a,0x314)==1&&rel[1][1]!=2);
    }
}
static void tests(Case& c){
    // Same live owner for 22 distinct body IDs. Rebind a late part, change
    // the owner's team, and restore it in another synchronous query.
    setup(c,32,22);
    for(u32 g=0;g<groups;g++)for(u32 i=0;i<22;i++)
        c.item[groups+22*g+i].owner=objectFor(g);
    btest::sync(c);
    compareGroups(c);assert(run(c,true)==0);
    auto late=groups+22*7+21;
    c.item[late].owner=objectFor(late);btest::sync(c);
    put(objectFor(late),0x314,2);c.item[late].canGrab=true;
    compareGroups(c);assert(c.trace.contacts.size()==1&&c.trace.alerts==1);
    assert(get<u32>(c.self+0x1950,32)==22);
    c.item[late].owner=objectFor(7);btest::sync(c);
    put(objectFor(7),0x314,2);compareGroups(c);assert(c.trace.alerts==1);
    put(objectFor(7),0x314,1);compareGroups(c);assert(run(c,true)==0);
    puts("PASS native collector repeated owners, single late rebind, team transitions and restored group");
    setup(c,32,22);
    assert(run(c,false)==704);
    assert(run(c,true)==0);
    auto enemy=32+4*22+7;
    put(objectFor(enemy),0x314,2);c.item[enemy].canGrab=true;
    compareGroups(c);assert(c.trace.contacts.size()==1&&c.trace.alerts==1);
    assert(get<u32>(c.self+0x1950,32)==22);
    rel[1][1]=2;assert(run(c,true)==704);rel[1][1]=0;
    c.self[0x1950+41]=0;assert(run(c,true)==32);
    c.self[0x1950+41]=1;
    put(c.self,0x314,-1);assert(run(c,true)==704);put(c.self,0x314,1);
    put(c.self,0x1950+48,objectFor(2));
    assert(run(c,true)==682);
    put(c.self,0x1950+48,c.self);
    assert(run(c,true)==22);
    puts("PASS native collector: 704 same team -> 0; one mixed group retained all 22; friendly fire, sentinel, other flags and exclusion owner");
    std::mt19937 rnd(110);
    for(int t=0;t<640;t++){
        setup(c,1+rnd()%50,1+rnd()%30);
        for(u32 j=groups;j<c.n;j++){
            auto& it=c.item[j];auto r=rnd()%45;
            if(r==0||r==1)put(it.owner,0x314,2);
            if(r==2)put(it.owner,0x314,-1);
            if(r==3)put(it.owner,0,base+0x1ae1e70);
            if(r==4)it.refs[2]=0;
            if(r==5)owners.hide(j);
            if(r==6)links[j].data[160]=0;
            if(r==7)handles.hide(j);
            if(r==8)put(live[j].data,80,j+0x1000000);
            if(r==9)it.owner[0x2e8]=1;
            it.close=bool(rnd()%3);it.canGrab=!(rnd()%10);
        }
        compareGroups(c);
    }
    puts("PASS 640 randomized native group expansions, eligible IDs in order, same accepted contacts and callbacks");
}
static void benchGroups(Case& c){
    c.timing=true;
    for(u32 n:{4,16,48,128}){
        for(int interleave:{0,4,1}){
            setup(c,n,22);
            if(interleave)for(u32 j=0;j<n;j+=interleave)
                put(objectFor(n+22*j),0x314,2);
            // Both arms use 0.5.2 AntBatch. Only change the call to box.
            u8 saved[5],stock[5]={0xe8};
            memcpy(saved,base+0x6ca485,5);put(stock,1,int(0x11a70b0-0x6ca48a));
            double timing[2][11]{};
            for(int round=0;round<11;round++)for(int i=0;i<2;i++){
                int opt=(round+i)%2;
                std::array<u8,5> code;memcpy(code.data(),opt?saved:stock,5);
                patch(0x6ca485,code);
                int count=2048/n;run(c,true);
                auto beforeTime=std::chrono::steady_clock::now();
                for(int j=0;j<count;j++)run(c,true);
                timing[opt][round]=std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-beforeTime).count()/count;
            }
            std::array<u8,5> code;memcpy(code.data(),saved,5);patch(0x6ca485,code);
            for(auto &q:timing)std::sort(q,q+11);
            printf("AntGather %lu groups x22, mixed=%d%% us/query batch=%.3f early=%.3f\n",n,interleave?100/interleave:0,timing[0][5],timing[1][5]);
        }
    }
}
static void samples(Case& c,bool ownerOnly){
    unsigned old=0,newer=0;
    for(u32 n:{2,8,32}){
        setup(c,n,22);
        if(ownerOnly){
            for(u32 g=1;g<n;g++)for(u32 i=0;i<22;i++)c.item[n+22*g+i].owner=objectFor(g);
            btest::sync(c);
        }
        put(objectFor(n+4),0x314,2);c.item[n+4].canGrab=true;
        for(int j=0;j<1536;j++){
            auto length=run(c,true);
            if(length==n*22)++old;
            else{assert(length==22);++newer;}
            assert(c.trace.alerts==1&&c.trace.contacts==std::vector<u32>{n+4});
        }
    }
    assert((ownerOnly?!old:old!=0)&&newer);Sleep(5100);
    for(int i=0;i<256;i++)run(c,true);
    printf("PASS %s %u original and %u new lists, one ordered outcome each\n",ownerOnly?"AntReuseSample":"AntCompare",old,newer);
}
static void runAll(Case& c,bool compare,bool ownerOnly){
    setupWorld();insert(1,groupColumn.header);
    replace(0xda0690,(ptr)makeShape);
    patch(0x18bc9c0+0x1b8,(ptr)sweep);
    if(compare)samples(c,ownerOnly);else{tests(c);benchGroups(c);}
}
}
int wmain(int argc,wchar_t** argv){
    setvbuf(stdout,nullptr,_IONBF,0);assert(argc==2||argc==3);process=GetCurrentProcess();
    assert(loadImage((u8*)LoadLibraryExW(argv[1],nullptr,DONT_RESOLVE_DLL_REFERENCES)));
    HMODULE module=LoadLibraryW(L"build\\smoke.dll");assert(module);
    auto address=GetProcAddress(module,"EML6_Load");bool (*load)(PluginInfo*);
    memcpy(&load,&address,8);PluginInfo ver{};
    assert(load&&load(&ver)&&ver.pluginVersion==0x900090000ULL);
    hook=bridge<Step>(0x40b1cd);gather=bridge<Collect>(0x6ca4af);
    assert(bridge<ptr>(0x6ca485)!=base+0x11a70b0);
    std::array<u8,14> original;memcpy(original.data(),base+0x11a70b0,14);
    initialize();patch(0x11a70b0,original);
    auto c=std::make_unique<Case>();gtest::runAll(*c,argc==3,argc==3&&!wcscmp(argv[2],L"owner"));return 0;
}
