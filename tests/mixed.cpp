// Timing and correctness of the actual native publisher, worker loop,
// range callback and join with independent stand-in jobs. No real world.
#define wmain originalSmoke
#include "test.cpp"
#undef wmain
namespace mixed {
using namespace crowd;
using Clock=std::chrono::steady_clock;
using Pose=enemyPose::Fn;
constexpr int capacity=2048;
struct alignas(64) Body {
    u8 head[192],root[64],bones[272*64];
};
struct alignas(64) Row {
    ptr* table;
    Body* body;
    Pose update;
    DWORD tid;
    unsigned visits;
    u8 padding[96];
};
static_assert(sizeof(Row)==128);
static Body units[capacity],expectedUnits[capacity];
static Row jobs[capacity];
static bool countVisits;
static void run(Row* job){
    if(countVisits){
        ++job->visits;job->tid=GetCurrentThreadId();
    }
    auto b=job->body;
    job->update(b->head,b->root);
}
static int counts[]={12,16,20,24,32,36,48,64};
static ptr table[]={nullptr,(ptr)run};
static void setup(int layout){
    std::mt19937 gen(6826);
    auto vanilla=Pose(base+0x1100b90);
    for(int i=0;i<capacity;i++){
        int n=layout==0?counts[gen()%8]:layout==1?((i%256<48)?64:12):20;
        liveTest::seed(liveTest::scene,n,i%2?8:7);
        auto &b=units[i];auto &e=expectedUnits[i];
        memcpy(b.head,liveTest::scene.head,192);memcpy(b.root,liveTest::scene.root,64);
        memcpy(b.bones,liveTest::scene.bones,n*272);
        put(b.head,16,b.bones);
        e=b;put(e.head,16,e.bones);vanilla(e.head,e.root);put(e.head,16,b.bones);
        jobs[i]={table,&b,vanilla,0,0,{}};
    }
}
static void exercise(int nc,Publish release){
    alignas(16) u8 pool[64]{},workers[16][80]{};
    ptr pairs[32]{};
    put(pool,8,pairs);put(pool,24,u64(nc));
    std::vector<std::thread> threads;
    for(int i=0;i<nc;i++){
        auto w=workers[i];pairs[i*2+1]=w;
        put(w,24,pool+32);
        put(w,40,CreateEventW(nullptr,FALSE,FALSE,nullptr));
        put(w,48,CreateEventW(nullptr,TRUE,FALSE,nullptr));
        w[56]=1;
        threads.emplace_back([w]{Sync(base+0x662e0)(w);});
        assert(WaitForSingleObject(get<HANDLE>(w,48),3000)==WAIT_OBJECT_0);
    }
    auto trial=[&](Publish fn,int n){
        fn(pool,Job(base+0x118fc00),jobs,n);
        Sync(base+0x65f10)(pool);
    };
    unsigned both=0;
    for(int layout:{0,1,2}){
        setup(layout);
        for(int n:{4,32,64,128,256,512,1024,2048}){
            for(auto &j:jobs){
                j.update=bridge<Pose>(enemyPose::sites[layout]);j.visits=0;j.tid=0;
            }
            countVisits=true;
            trial(release,n);
            int main=0,other=0;
            for(int j=0;j<capacity;j++){
                assert(jobs[j].visits==unsigned(j<n));
                if(j<n){
                    assert(!memcmp(&units[j],&expectedUnits[j],sizeof(Body)));
                    if(jobs[j].tid==GetCurrentThreadId())main++;else other++;
                }
            }
            both+=main&&other;
            countVisits=false;
            double ms[3][15]{};
            for(int iter=0;iter<15;iter++)for(int slot=0;slot<3;slot++){
                int v=(iter+slot)%3;
                auto pose=bridge<Pose>(enemyPose::sites[layout]);
                for(int i=0;i<n;i++)jobs[i].update=pose;
                auto dispatchFn=v==2?release:v==1?ranges::dispatch:crowd::dispatch;
                trial(dispatchFn,n);
                auto start=Clock::now();
                for(int j=0;j<12;j++)trial(dispatchFn,n);
                ms[v][iter]=std::chrono::duration<double,std::micro>(Clock::now()-start).count()/12;
            }
            for(auto &a:ms)std::sort(a,a+15);
            printf("workers=%d layout=%s n=%d claims=%d us plain=%.3f v053=%.3f v061=%.3f\n",
                   nc,layout==0?"mixed":layout==1?"cluster":"same20",n,
                   ranges::plan<ranges::scene>(n,nc).units,ms[0][7],ms[1][7],ms[2][7]);
        }
    }
    for(int i=0;i<nc;i++){workers[i][56]=0;SetEvent(get<HANDLE>(workers[i],40));}
    for(auto& t:threads)t.join();
    for(int i=0;i<nc;i++){
        CloseHandle(get<HANDLE>(workers[i],40));CloseHandle(get<HANDLE>(workers[i],48));
    }
    assert(both);
    printf("PASS %d workers; caller and workers both ran in %u/24 checked batches, output matches native; 1 visit per active record\n",nc,both);
}
}
int wmain(int argc,wchar_t** argv){
    setvbuf(stdout,nullptr,_IONBF,0);
    assert(argc==2&&support());process=GetCurrentProcess();
    assert(loadImage((u8*)LoadLibraryExW(argv[1],nullptr,DONT_RESOLVE_DLL_REFERENCES)));
    DWORD old,tmp;
    assert(VirtualProtect(base+0x1755000,0x2000,PAGE_READWRITE,&old));
    checks::imports();
    assert(VirtualProtect(base+0x1755000,0x2000,old,&tmp));
    auto lib=LoadLibraryW(L"build\\smoke.dll");assert(lib);
    auto proc=GetProcAddress(lib,"EML6_Load");
    decltype(&EML6_Load) load;
    memcpy(&load,&proc,8);PluginInfo info{};
    assert(load&&load(&info)&&info.pluginVersion==0x900090000ULL);
    auto release=bridge<crowd::Publish>(crowd::queues[0].at);
    assert(release!=crowd::Publish(base+0x65e90));
    for(int nc:{7,15})mixed::exercise(nc,release);
    return 0;
}
