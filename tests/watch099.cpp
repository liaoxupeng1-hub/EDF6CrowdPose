// Execute the production plugin on the existing private fixture. The game is
// never started. Park a synthetic endpoint and read the independent file
// WHILE the main thread is still inside it. Test an unpaired internal signal.
#define wmain earlier
#include "test.cpp"
#undef wmain
#include "stage083.inc"
#include <thread>
#include <string>
namespace ww {
namespace f=frame94;
namespace s=f::sync97;
namespace h=f::boundary96;
namespace r=f::route97;
using Pair=u64(*)(u8*,u8*);
using One=u64(*)(u8*);
using Tick=u64(*)(u8*,float);
static u8 scene[96],events[72],tick[16],camera[320];
static HANDLE resume;
static std::atomic<bool> doneFlag{};
static unsigned scenario,depth,mode,calls;
static u64 next(){return 1;}
static u64 record(u8*,u8,u8){return 7;}
static u64 fence(u8*){return 9;}
static u64 skip(){return 0;}
static u64 startTime(u8* p){return u64(p);}
static int reset(u8*,u8){return 83;}
static u64 clean(u8*){return 42;}
static void resolve(ptr,u8*){}
static void stopHere(){
    LARGE_INTEGER a,b;assert(QueryPerformanceCounter(&a));
    SetLastError(11);
    assert(WaitForSingleObject(resume,10000)==WAIT_OBJECT_0);
    assert(QueryPerformanceCounter(&b));
    if(scenario==2)printf("HELD %llu\n",u64(b.QuadPart-a.QuadPart));
}
static u64 advance(u8* ctx,float){
    assert(ctx==scene);
    if(scenario==1)stopHere();
    const unsigned n=scenario==3?2:1;
    for(unsigned j=0;j<n;++j){
        assert(bridge<s::Timer>(s::timerCall)(events+8)==events+8);
        if(scenario==2)stopHere();
        if(scenario==6)break;
        assert(bridge<s::Reset>(s::resetCall)(events,0)==83);
        assert(bridge<s::Clean>(s::cleanupCall)(events)==42);
    }
    SetLastError(0x99);_mm_setcsr(0x3f80);return 45;
}
static void boom(u8* obj){
    assert(obj==scene);++depth;++calls;
    if(depth<4)bridge<bomb97::Blast>(bomb97::site)(obj);
    else stopHere();
    --depth;
}
static u64 bullet(u8* arg,u8*){
    if(scenario==3)bridge<bomb97::Blast>(bomb97::site)(arg);
    return 7;
}
static u64 physics(u8*,u8*,u8*,float dt){
    if(scenario==4&&dt==1.0f)stopHere();
    SetLastError(98);_mm_setcsr(0x5f80);
    return 6;
}
static u64 update(u8* sys,float,u32 steps){
    assert(bridge<f::Record>(f::recordSite)(sys,0,0)==7);
    for(unsigned step=1;step<=steps;++step){
        const unsigned original=scenario;
        if(step!=2)scenario=0;
        for(int k=0;k<8;k++){
            if(k==0||k==6)bridge<Pair>(h::pc[k])(sys,tick);
            else bridge<One>(h::pc[k])(sys);
            if(k==4&&scenario==5)stopHere();
            if(k==6)bridge<Pair>(r::at[4])(sys,tick);
        }
        assert(bridge<phase92::Native>(phase92::before)(sys,tick,sys,1.0f)==6);
        assert(GetLastError()==98&&_mm_getcsr()==0x5f80);
        assert(bridge<phase92::Native>(phase92::after)(sys,tick,sys,2.0f)==6);
        scenario=original;
    }
    return 3;
}
static u64 primary(u8* sys,u8*){
    assert(bridge<Tick>(r::at[3])(sys,1.f)==45);
    assert(GetLastError()==0x99&&_mm_getcsr()==0x3f80);
    return 11;
}
static void driveView(){
    auto v=bridge<visibility::Resolve>(visibility::processSite);
    while(!doneFlag.load()){v(nullptr,camera);Sleep(11);}
}
static void run(){
    proxyTest::replace(bomb97::target,(ptr)boom);
    for(int k=0;k<8;++k)proxyTest::replace(h::dest[k],k?(ptr)skip:(ptr)primary);
    proxyTest::replace(f::pollTarget,(ptr)next);
    proxyTest::replace(f::systemTarget,(ptr)update);
    proxyTest::replace(f::recordTarget,(ptr)record);
    proxyTest::replace(f::fenceTarget,(ptr)fence);
    proxyTest::replace(phase92::step,(ptr)physics);
    proxyTest::replace(r::dest[3],(ptr)advance);
    proxyTest::replace(r::dest[4],(ptr)bullet);
    proxyTest::replace(0x66ca0,(ptr)startTime);
    proxyTest::replace(0x50dd0,(ptr)reset);
    proxyTest::replace(0x111bbb0,(ptr)clean);
    proxyTest::replace(0x12d6116,(ptr)resolve);
    auto poll=bridge<f::Poll>(f::gate);
    std::thread view(driveView);
    assert(poll()==1);
    auto step=[&](){
        assert(bridge<f::System>(f::systemSite)(scene,1.0f,3)==3);
        assert(bridge<f::Fence>(f::fenceSite)(scene)==9);
        assert(poll()==1);
    };
    for(unsigned j=0;j<180;j++)step();
    if(!mode){
        for(scenario=1;scenario<=5;++scenario){
            printf("BLOCK %u\n",scenario);
            step();
            Sleep(400);
        }
        assert(calls==4&&depth==0);
    }
    scenario=6;step();
    scenario=0;
    if(!mode){for(unsigned j=0;j<110;++j){Sleep(50);step();}}
    doneFlag.store(true);
    view.join();
    puts("PASS active thread, protected FP state and original endpoints");
}
}
int wmain(int argc,wchar_t** argv){
    using namespace ww;
    assert(argc==4);
    project83::image(argv[1]);
    mode=unsigned(_wtoi(argv[3]));
    assert(project83::plugin(argv[2])==0x900090000ULL);
    if(mode==2)return 0;
    resume=CreateEventW(nullptr,FALSE,FALSE,nullptr);assert(resume);
    std::thread control([]{
        if(mode)return;
        for(int k=0;k<5;k++){assert(getchar()=='x');assert(SetEvent(resume));}
    });
    run();control.join();CloseHandle(resume);return 0;
}
