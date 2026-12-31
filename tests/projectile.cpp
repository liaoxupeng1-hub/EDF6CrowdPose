// Only private EDF mappings and synthetic property, body and query storage.
// Never loads W1, an installed plugin, or any code from another mod.
#define FIXTURE
#include "../src/plugin.cpp"
#include <algorithm>
#include <array>
#include <cassert>
#include <chrono>
#include <random>
#include <thread>
#include <vector>
namespace shots {
using namespace bullet;
template<typename T>static void put(u8* a,int off,T value){memcpy(a+off,&value,sizeof value);}
template<typename T>static void patch(u32 r,T v){
    u32 old,temp;assert(VirtualProtect(base+r,sizeof v,PAGE_EXECUTE_READWRITE,&old));
    memcpy(base+r,&v,sizeof v);
    assert(FlushInstructionCache(process,base+r,sizeof v)&&VirtualProtect(base+r,sizeof v,old,&temp));
}
template<typename T>T target(u32 offset){return T(base+offset+5+get<int>(base,offset+1));}
constexpr int M=20000;
template<int Size>struct alignas(16) Blob{u8 data[Size];};
using Obj=Blob<0xd40>;
static Obj obj,initial,ref;
static Blob<176> body[M],links[70],root,head;
static Blob<272> handles[M];
static u32 input[M],ray[M],sphere[M],refA[M],refB[M];
static u8 sys[512],havok[512],filterObj[256],filterRoot[64],map[128];
static u8* r=havok+32;
static u8* receiver=obj.data+0x800;
static std::mt19937 gen(0x51a29);
static Split stockOne,one;
static Both stockTwo,two[2];
static Add add,stockAdd;
static int grows;
struct PropertyTable{
    u8 meta[48];u32 bits[(M+31)/32];u8* row[M];
    void init(u16 key){
        put(meta,8,bits);put(meta,24,u32(M));put(meta,32,row);
        memset(bits,255,sizeof bits);
        u32 bucket=__builtin_bswap32(key*0x9e3779b1u)&7;
        while(get<u16>(map,bucket*16)!=65535)bucket=(bucket+1)&7;
        put(map,bucket*16,key);put(map,bucket*16+8,meta);
    }
};
static PropertyTable owners,groups,parts;
static u32* reserve(void*,int n,u32* data,int old,u32* flags){
    assert(n<=M&&n==old+1);++grows;
    *flags=0x80000000u|u32(M);
    return data;
}
static void systemSetup(){
    patch(0x20b2958,sys+0);patch(0x20b2970,filterRoot+0);
    put(sys,0x68,havok+0);put(filterRoot,8,filterObj+0);
    put(filterObj,0,base+filterVT);put(r,0,base+readerVT);
    put(r,24,body+0);put(r,32,u32(M));
    put(r,0xb8,map+0);put(r,0xc4,7u);memset(map,0xff,sizeof map);
    owners.init(0);parts.init(0x8001);groups.init(1);
    for(int i=0;i<M;i++){
        input[i]=u32(i)|0x83000000;
        put(body[i].data,80,input[i]);body[i].data[84]=1;
        put(body[i].data,140,u32(gen()));
        parts.row[i]=handles[i].data;owners.row[i]=sys+400;
        put(handles[i].data,0xf0,input[i]);put(handles[i].data,0x100,sys+16);
    }
    std::array<u8,14> thunk;
    jump(thunk.data(),(ptr)reserve);patch(0x107320,thunk);
    stockOne=Split(base+0x1079d0);
    stockTwo=Both(base+0x2359c0);
    stockAdd=Add(base+0x109da0);
    one=target<Split>(oneSite);two[0]=target<Both>(twoSites[0]);two[1]=target<Both>(twoSites[1]);
    add=target<Add>(addSite);
}
static void prepare(int n,int cap= M){
    auto core=obj.data;
    memset(core,0,sizeof obj);
    put(receiver,0,base+0x179e128);put(receiver,136,core);receiver[41]=1;
    put(core,0x818,IDs{input,n,u32(0x80000000u|M)});
    put(core,0x8c8,IDs{ray,0,0x80000000u|u32(cap)});
    put(core,0x8d8,IDs{sphere,0,0x80000000u|u32(cap)});
    put(core,0x890,12u);put(core,0x894,11u);
    for(int i=0;i<32;i++)put(filterObj,36+i*4,u32(gen()));
}
static void invoke(bool use,int which){
    auto a=obj.data;
    if(which==0)(use?one:stockOne)(a+0x8d8,a+0x818,a+0xb80,a+0xc00,a+0xbe0,get<u32>(a,0x894));
    else (use?two[which%2]:stockTwo)(a,a+0xbb0,a+0xc00,which==3?0:1);
}
static void layers(){
    u32 mask=0x7fff8000u;
    for(int trial=0;trial<5400;trial++){
        int n=trial==0?maxIDs+1:trial==1?maxIDs:trial<21?trial-2:12+gen()%630;
        prepare(n,trial%9==0?n/8:M);
        for(auto q:{0x890,0x894})put(obj.data,q,trial%2?u32(gen()):u32(gen()&31));
        for(int i=0;i<16;i++)obj.data[0xbb0+i]=gen(),obj.data[0xc00+i]=gen();
        for(int i=0;i<n;i++){
            int k=gen()%M;
            u32 id=get<u32>(body[k].data,80);
            input[i]=i%9==1?input[i-1]:i%17==2?0xffffffffu:i%19==7?id^0x01000000:i%29==2?u32(M+99):id;
            body[k].data[84]=gen()%9?3:0;
            u32 v=gen();if(i%3==0)v=(v&~mask)|(get<u32>(obj.data,i&1?0x890:0x894)&mask);
            put(body[k].data,140,v);
        }
        initial=obj;
        for(int which:{0,1,2,3}){
            obj=initial;grows=0;memset(ray,0xcd,(n+4)*4);memset(sphere,0xab,(n+4)*4);
            invoke(false,which);int g=grows;ref=obj;
            memcpy(refA,ray,(n+4)*4);memcpy(refB,sphere,(n+4)*4);
            obj=initial;grows=0;memset(ray,0xcd,(n+4)*4);memset(sphere,0xab,(n+4)*4);
            invoke(true,which);
            assert(g==grows&&!memcmp(&obj,&ref,sizeof obj)&&!memcmp(refA,ray,(n+4)*4)&&!memcmp(refB,sphere,(n+4)*4));
        }
    }
    puts("PASS 21600 native bullet split comparisons: both dual sites, single, empty, group bits, layer masks, stale ID, disabled body, duplicate, invalid, original growth count, full object and output sentinels");
}
static unsigned filterCalls;
static bool observe(ptr,u32,const u8*,const u8* b){
    unsigned i=filterCalls++%22;
    assert(get<u32>(b,80)==input[i]);
    return i%2==0;
}
static void special(){
    prepare(22);
    for(unsigned i=0;i<22;i++){
        input[i]=0x83000000u|i;body[i].data[84]=3;
    }
    auto core=obj.data;
    ptr foreign[9]{};foreign[6]=(ptr)observe;
    put(filterObj,0,foreign+0);
    invoke(true,1);
    assert(filterCalls==44&&get<int>(core,0x8d0)==11&&get<int>(core,0x8e0)==11);
    for(unsigned i=0;i<11;i++)assert(ray[i]==input[i*2]&&sphere[i]==input[i*2]);
    put(filterObj,0,base+filterVT);
    put(core,0x8d8,IDs{input,0,0x80000000u|22u});
    assert(!bullet::filter<false>(core+0x8d8,core+0x818,nullptr,nullptr,11u));
    put(core,0x8d8,IDs{ray,0,0x80000000u|22u});
    assert(!bullet::filter<true>(core+0x8d8,core+0x818,core+0xbb0,core+0xc00,11u));
    puts("PASS foreign filter observed 44 ordered native calls, aliasing rejected before writes");
}
static void setupGroup(int n){
    prepare(0);memset(groups.bits,0,sizeof groups.bits);groups.bits[0]=1;groups.row[0]=root.data;
    put(root.data,160,head.data);put(root.data,168,u64(n));
    put(head.data,0,n?links[0].data:head.data);
    for(int i=0;i<=n;i++){
        int j=i?i:0;
        u32 id=u32(j)|0x83000000u;
        input[i]=id;body[i].data[84]=1;
        put(links[i].data,0,i==n-1?head.data:links[i+1].data);put(links[i].data,16,handles[j].data);
        links[i].data[160]=1;
    }
}
static void compareGroups(){
    u32 id=0x83000000u;
    for(int q=0;q<1600;q++){
        int n=gen()%67;
        setupGroup(n);
        for(int j=0;j<n;j++){
            if(gen()%8==0)links[j].data[160]=0;
            if(j&&gen()%9==0)put(links[j].data,16,handles[j-1].data);
        }
        if(q%11==2)groups.bits[0]=0;
        if(q%13==3)put(receiver,48,owners.row[0]);
        if(q%17==4)receiver[41]=0;
        if(q%19==5)put(receiver,136,ptr(nullptr));
        if(q%23==6)put(receiver,48,sys+352);
        put(receiver,24,IDs{input,3,0x80000000u|u32(q%5==0?7:M)});
        initial=obj;
        u32 wanted[80];
        memset(input,0xf2,sizeof wanted);grows=0;stockAdd(receiver,id);ref=obj;
        int j=grows;memcpy(wanted,input,sizeof wanted);
        obj=initial;memset(input,0xf2,sizeof wanted);grows=0;add(receiver,id);
        assert(grows==j&&!memcmp(input,wanted,sizeof wanted)&&!memcmp(&obj,&ref,sizeof obj));
    }
    puts("PASS 1600 native collector comparisons: changed head, active toggle, handle substitution, repeated part, owner exclusion, absent group, disabled expansion, growth and capacity");
}
template<class F> static void speed(const char* label,int n,int runs,const F& run){
    double v[2][13]{};
    for(int k=-1;k<13;k++)for(int j=0;j<2;j++){
        int alt=(k+j+1)%2;
        auto start=std::chrono::steady_clock::now();
        for(int i=0;i<runs;i++)run(alt,i);
        auto stop=std::chrono::steady_clock::now();
        if(k>=0)v[alt][k]=std::chrono::duration<double,std::nano>(stop-start).count()/runs;
    }
    for(auto& t:v)std::sort(t,t+13);
    printf("BULLET_BENCH path=%s n=%d stock_ns=%.2f tested_ns=%.2f diff_pct=%.2f\n",label,n,v[0][6],v[1][6],100*(v[1][6]/v[0][6]-1));
}
static void bench(){
    gen.seed(19745);
    for(int n:{1,4,8,22,48,64}){
        setupGroup(n);
        speed("group",n,25000,[&](int v,int){put(receiver,32,0);(v?add:stockAdd)(receiver,0x83000000);});
    }
    for(int n:{1,4,8,12,22,88,512,2048,4096}){
        prepare(n);
        for(int j=0;j<n;j++){
            int k=gen()%M;input[j]=0x83000000u|u32(k);
            put(body[k].data,140,u32(gen()%32));body[k].data[84]=3;
        }
        for(int which:{0,1})speed(which?"dual":"single",n,160000/n,[&](int v,int){invoke(v,which);});
    }
}
static void injection(){
    assert(groupOK()&&listsOK());
    for(int j=1;j<=3;j++){fail=j;assert(!installLayers()&&listsOK());}
    fail=1;assert(!installGroups()&&groupOK());fail=-1;
    for(int j:{0x109f6f,0x232e5e,0x22fe88,0x11a9ec0}){
        auto x=base[j];patch(j,u8(x^1));assert(!installGroups());patch(j,x);
    }
    for(int j:{0x2343cf,0x234995,0x234baf,0x1079d0,0x2359c0,0xd93700,0xdab170}){
        auto x=base[j];patch(j,u8(x^1));assert(!installLayers());patch(j,x);
    }
    assert(groupOK()&&listsOK()&&gather::valid());
    puts("PASS bullet transactions: 4 rollbacks and 11 foreign signatures rejected, AntGather shared collector unchanged");
}
static void run(LPCWSTR mode){
    auto is=[&](LPCWSTR x){return wcscmp(mode,x)==0;};
    if(is(L"rollback")){injection();return;}
    bool older=is(L"baseline"),clash=is(L"clash"),disabled=is(L"disabled");
    if(clash)patch(0x109f6f,u8(base[0x109f6f]^1));
    auto lib=LoadLibraryW(older?L"build\\plain052.dll":L"build\\projectile.dll");assert(lib);
    auto sym=GetProcAddress(lib,"EML6_Load");decltype(&EML6_Load) init;
    memcpy(&init,&sym,8);
    PluginInfo ver{};
    assert(init&&init(&ver)&&ver.pluginVersion==(older?0x500020000ULL:0x900090000ULL));
    systemSetup();
    assert((one==stockOne)==(older||disabled)&&(two[0]==stockTwo)==(older||disabled)&&(two[1]==stockTwo)==(older||disabled));
    assert((add==stockAdd)==(older||disabled||clash));
    assert((target<ptr>(gather::site)==base+0x11a70b0)==clash);
    if(clash){puts("PASS shared collector conflict: no AntGather or BulletGroups patch; independent layer path remains");return;}
    assert(crowd::sig(0x109da0,610,0x4ce67c75));
    if(older||disabled){puts("PASS base: original three splitting sites and group addition intact");bench();return;}
    if(!is(L"timing")){layers();compareGroups();special();}
    if(is(L"daily")||is(L"timing"))bench();
}
}
int wmain(int argc,wchar_t** argv){
    assert(argc==3);setvbuf(stdout,nullptr,_IONBF,0);process=GetCurrentProcess();
    assert(loadImage((u8*)LoadLibraryExW(argv[1],nullptr,DONT_RESOLVE_DLL_REFERENCES)));
    shots::run(argv[2]);return 0;
}
