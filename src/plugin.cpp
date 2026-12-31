#include "loader.h"
#include <wincrypt.h>
// Optional one-shot witnesses. No per-frame timers, locks or file writes
// after the first successful use of each operation.
namespace usage {
enum Kind { pose, wide, animation, scene, tail, count };
static std::atomic<bool> seen[count]{};
static void once(Kind k,u32 n){
    if(seen[k].load(std::memory_order_relaxed)||seen[k].exchange(true,std::memory_order_relaxed))return;
    const char* const names[]={"USED EnemyPose bones=","USED ProxyWide parts=",
        "USED CrowdJobs animation records=","USED CrowdJobs scene records=","USED ProxyWideTail remainder="};
    logline(names[k],n,true);
}
}
#include "math.h"
#include "sweep.h"
#include <cpuid.h>
#include "crowd.h"
#include "impact.h"
#include "ant_contact.h"
#include "ai_queue.h"
namespace actorProbe::detail84 {static void step();}
#include "step_targets.h"
#include "ant_gather.h"
using Sync=void(*)(u8*);
#include "proxy_box.h"
#include "nodes.h"
#include "proxy.h"
using Draw=void(*)(u8*,void*,u8*,void*);
using Upload=void(*)(u8*,void*,float*);
static bool support(){
    unsigned a,b,c,d;
    if(!__get_cpuid(1,&a,&b,&c,&d) || !(c&bit_AVX) || !(c&bit_OSXSAVE))return false;
    asm volatile("xgetbv":"=a"(a),"=d"(d):"c"(0));
    return (a&6)==6;
}
static bool separate(const void *a,size_t n,const void *b,size_t m){
    auto x=uintptr_t(a),y=uintptr_t(b);
    return x<y?y-x>=n:x-y>=m;
}
#include "enemy_pose.h"
#include "parallel_range.h"
#include "insects.h"
#include "scene_wake.h"
static __attribute__((noinline)) void pack(u8* sk,void* ctx,const u8* rec,const float* pose,unsigned count){
    alignas(32) float out[12288];
    skin(rec,pose,out,count);
    Upload(base+0x113f860)(sk+72,ctx,out);
}
#include "palette081.h"
static void syncPose(u8* sk){
    if(!sk[176]&&palette081::stream){
        auto n=get<u64>(sk,32);
        auto r=get<u8*>(sk,16);auto dst=get<u8*>(sk,48);
        if(palette081::copyOK(sk,r,dst,n)){
            if(palette081::probe){++palette081::watch.s.clean;palette081::small::sync(true,n);}
            return palette081::copyLive(r,dst,unsigned(n));
        }
    }
    if(palette081::probe)palette081::small::sync(false,0);
    if(sk[176]){
        auto model=get<u8*>(sk,0);
        auto n=get<u64>(sk,32);
        auto r=get<u8*>(sk,16);
        auto dst=get<float*>(sk,48);
        if(model && model[240]!=1 && n && n<=1024 && r && dst &&
           separate(dst,n*64,r,n*272) && separate(sk,177,dst,n*64) && separate(sk,177,r,n*272))
            return fuse(sk,r,dst,unsigned(n),get<int>(model,72)==0);
    }
    Sync(base+0x11005e0)(sk);
    Sync(base+0x1100f10)(sk);
    Sync(base+0x11005e0)(sk);
}
template<unsigned Site>static void drawRoute(u8* sk,void* ctx,u8* list,void* extra){
    int n=get<int>(sk,32);
    if(n<=0)return;
    if(n<=1024 && list && get<u8*>(sk,16) && get<float*>(list,8)){
        auto r=get<u8*>(sk,16);auto p=get<float*>(list,8);
        if(palette081::probe)return palette081::measure(sk,ctx,r,p,unsigned(n),Site,list);
        if(unsigned(n)<=palette081::small::limit&&palette081::small::enabled)return palette081::small::upload(sk,ctx,r,p,unsigned(n));
        if(palette081::wide&&n>=16)return palette081::render(sk,ctx,r,p,unsigned(n),true,nullptr);
        return pack(sk,ctx,r,p,unsigned(n));
    }
    Draw(base+0x11009a0)(sk,ctx,list,extra);
}
static void drawPose(u8* sk,void* ctx,u8* list,void* extra){drawRoute<0>(sk,ctx,list,extra);}
struct Check {u32 r,n,h;};
constexpr Check gates[]={
    {0x11005e0,957,0x5367d789},{0x1100f10,94,0x4be45958},{0x6c06aa,77,0xd98b81de},
    {0x11009a0,495,0x2e9ec7f5},{0x1104125,22,0x30121907},{0x113f860,48,0x13aa0dc3},
    {0x113d240,14,0x57245180}
};
static bool verify(){
    for(auto c:gates){
        u8 data[1024];
        if(!imageRange(c.r,c.n)||!read(base+c.r,data,c.n))return false;
        u32 hash=2166136261U;
        for(u32 i=0;i<c.n;i++)hash=(hash^data[i])*16777619U;
        if(hash!=c.h)return false;
    }
    return true;
}
#include "transpose082.h"
namespace anim082::rows { static bool enabled=false; }
struct Edit{
    u32 r,n;
    ptr handler;
    u32 slotTarget=0;
    u8 original[80]{},replacement[80]{};
    u32 protection{};
    bool tailJump=false;
    // Prepared replacement with a single ordinary CALL at a specified offset,
    // or a fixed short continuation. Reuse the same rollback and ownership checks.
    int prepared=-1;
};
#ifdef FIXTURE
static int fail=-1;
#endif
template<class Verify> static bool commitEdits(Edit* edits,int count,const Verify& check){
    if(count<=0||count>256)return false;
    auto page=allocateNear();
    if(!page)return false;
    bool ok=true;
    for(int i=0;i<count;i++){
        auto &e=edits[i];
        if(!e.n||e.n>sizeof e.original||(e.slotTarget&&e.n!=8)){ok=false;break;}
        if(e.prepared>=0){
            if(e.tailJump||e.slotTarget||e.prepared>int(e.n)||
               (e.handler&&e.prepared+5>int(e.n))||(!e.handler&&e.prepared!=int(e.n))){ok=false;break;}
            if(e.handler){
                jump(page+i*16,e.handler);
                ok=ok&&relcall(base+e.r+e.prepared,page+i*16,e.replacement+e.prepared);
            }
            ok=ok&&read(base+e.r,e.original,e.n);
            continue;
        }
        if(e.r==piece082::transpose){
            if(e.handler||e.slotTarget||e.n!=sizeof piece082::code){ok=false;break;}
            memcpy(e.replacement,piece082::code,sizeof piece082::code);
            ok=ok&&read(base+e.r,e.original,e.n);
            continue;
        }
        if(e.slotTarget){
            memcpy(e.replacement,&e.handler,8);
            auto expect=base+e.slotTarget;
            memcpy(e.original,&expect,8);
            continue;
        }
        if(e.r==crowd::distance){
            // Restore W from the original location (BLENDPS), compute r*r,
            // resume at the unchanged XYZ squaring, Y+X+Z sum and strict test.
            const u8 ops[]={0x66,0x0f,0x3a,0x0c,0xda,8,0x0f,0x28,0xc7,0xf3,0x0f,0x59,0xc7,0xeb,38};
            memset(e.replacement,0x90,e.n);
            memcpy(e.replacement,ops,sizeof ops);
            ok=ok && read(base+e.r,e.original,e.n);
            continue;
        }
        jump(page+i*16,e.handler);
        memset(e.replacement,0x90,e.n);
        ok=ok && read(base+e.r,e.original,e.n);
        if(e.r==impact::gate)ok=ok && impact::encode(e.replacement,page+i*16);
        else if(e.r==0x542ce7){
            // Current ID in EDX, system in RCX. The raw body field is
            // original RSP+68. The two results return in XMM0. Preserve
            // the no-handle branch, then rejoin before the native owner
            // check and the independent SwarmPerf site at 542D28.
            if(e.n!=0x35||!e.handler){ok=false;break;}
            auto z=e.replacement;
            const u8 dst[]={0x4c,0x8d,0x44,0x24,0x68};
            memcpy(z,dst,5);
            ok=ok&&relcall(base+e.r+5,page+i*16,z+5);
            const u8 pair[]={0x66,0x48,0x0f,0x7e,0xc7,0x66,0x0f,0x73,0xd8,8,
                             0x66,0x48,0x0f,0x7e,0xc0,0x48,0x85,0xff,0x0f,0x84};
            static_assert(sizeof pair==20);
            memcpy(z+10,pair,sizeof pair);
            const int32_t next=0x542ffc-(e.r+34);
            memcpy(z+30,&next,4);z[34]=0xeb;z[35]=u8(e.n-36);
        }
        else if(e.r==0x542b97){
            if(e.n!=57||!e.handler){ok=false;break;}
            ok=ok&&relcall(base+e.r,page+i*16,e.replacement);
            e.replacement[5]=0xeb;e.replacement[6]=50;
        }
        else if(e.r==0x542e26){
            if(e.n!=21||!e.handler){ok=false;break;}
            const u8 ops[]={0x4c,0x8b,0x09, 0x44,0x8b,0x44,0x24,0x38, 0x8b,0x97,0xf0,0,0,0};
            memcpy(e.replacement,ops,sizeof ops);
            ok=ok&&relcall(base+e.r+14,page+i*16,e.replacement+14);
        }
        else ok=ok && relcall(base+e.r,page+i*16,e.replacement);
        // Preserve the caller's tail transfer, including the original return
        // address and both stack arguments. All other call sites use CALL.
        if((e.r==0x1104165||e.tailJump)&&ok){
            if(e.n!=5||e.original[0]!=0xe9){ok=false;break;}
            e.replacement[0]=0xe9;
        }
        if(e.r==0x232ad5){
            if(e.n!=18){ok=false;break;}
            const u8 result[]={0x4c,0x8b,0x7c,0x24,0x20,0x33,0xed};
            memcpy(e.replacement+5,result,sizeof result);
        }
        if(e.r==0x1165cf8&&anim082::rows::enabled){
            if(e.n!=7){ok=false;break;}
            e.replacement[5]=0x85;e.replacement[6]=0xc0;
        }
        if(e.r==crowd::rotate){
            // MOVAPS XMM7,XMM0 / MOVHLPS XMM12,XMM0. Only the low lanes are consumed.
            const u8 unpack[]={0x0f,0x28,0xf8,0x44,0x0f,0x12,0xe0};
            memcpy(e.replacement+5,unpack,sizeof unpack);
        }
    }
    u32 tmp;
    HMODULE self;
    ok=ok && VirtualProtect(page,4096,PAGE_EXECUTE_READ,&tmp) && FlushInstructionCache(process,page,4096) &&
        GetModuleHandleExW(5,(LPCWSTR)&paths,&self);
    int open=0,written=0;
    while(ok && open<count){
        auto &e=edits[open];
        ok=VirtualProtect(base+e.r,e.n,PAGE_EXECUTE_READWRITE,&e.protection);
        if(ok)++open;
    }
    ok=ok && check();
    while(ok && written<count){
        auto &e=edits[written];
        auto pc=base+e.r;
        if(!match(e.r,e.original,e.n)){ ok=false;break; }
        if(e.slotTarget){
            ptr expect=base+e.slotTarget;
            if(InterlockedCompareExchangePointer((ptr*)pc,e.handler,expect)!=expect){ok=false;break;}
        }else memcpy(pc,e.replacement,e.n);
        ++written;
        ok=FlushInstructionCache(process,pc,e.n) && match(e.r,e.replacement,e.n);
#ifdef FIXTURE
        if(written==fail)ok=false;
#endif
    }
    bool clean=true;
    if(!ok)while(written){
        auto &e=edits[--written];
        if(!match(e.r,e.replacement,e.n)){clean=false;continue;}
        if(e.slotTarget){
            if(InterlockedCompareExchangePointer((ptr*)(base+e.r),base+e.slotTarget,e.handler)!=e.handler)clean=false;
        }else memcpy(base+e.r,e.original,e.n);
        if(!FlushInstructionCache(process,base+e.r,e.n)||!match(e.r,e.original,e.n))clean=false;
    }
    while(open){
        auto &e=edits[--open];
        if(!VirtualProtect(base+e.r,e.n,e.protection,&tmp))logline("WARNING protection restore failed");
    }
    if(!ok && clean)VirtualFree(page,0,MEM_RELEASE);
    if(!clean)logline("ERROR incomplete rollback; restart required");
    return ok;
}
#include "key093.h"
#include "nav098.h"
#include "particle098.h"
#include "hang099.h"
#include "frame094.h"
#include "roster096.h"
#include "bomb097.h"
#include "parts097.h"
#include "phase092.h"
#include "motion092.h"
#include "anim_probe082.h"
#include "anim082.h"
#include "piece082.h"
#include "piece_batch082.h"
#include "fx_routes.h"
#include "shot_profile082.h"
#include "bullet.h"
#include "area_reader097.h"
#include "contact098.h"
#include "battle098_ledger.h"
#include "silk.h"
#include "target084.h"
#include "history085.h"
#include "actor_probe083.h"
#include "aim087.h"
#include "mechanical.h"
#include "post.h"
#include "visibility.h"
#include "query080.h"
struct Extra{bool jobs=false,still=false,pick=false,drop=false,area=false,proxyBatch=false,box=false,enemy=false,groups=false,contact=false,points=false,collect=false,insect=false,pace=false;};
static bool install(bool bounds,bool palette,bool sweepOn=false,Extra x={}){
    const bool pose=bounds||palette;
    auto check=[&]{return support() && (!nodes::enabled||(x.box&&nodes::valid())) && (!x.insect||insects::valid()) && (!x.pace||wake::valid()) && (!pose || verify()) && (!sweepOn || sweep::validCode()) && (!x.jobs||crowd::poolOK()) && (!x.still||crowd::stillOK()) && (!x.pick||crowd::distanceOK()) && (!x.drop||crowd::dropOK()) && (!x.area||impact::valid()) && (!x.proxyBatch||proxy::valid()) && (!x.enemy||enemyPose::valid()) && (!x.contact||ant::valid()) && (!x.points||targets::valid()) && (!x.collect||(x.contact&&ant::batch::enabled&&gather::valid())) && (!ant::batch::enabled||ant::batch::valid()) && (!x.box||(x.proxyBatch&&proxyBox::valid()));};
    if(!check())return false;
    if(sweepOn && sweep::tls==TLS_OUT_OF_INDEXES){
        sweep::tls=TlsAlloc();
        if(sweep::tls==TLS_OUT_OF_INDEXES)return false;
    }
    Edit edits[38]{};
    int count=0;
    if(bounds)edits[count++]={0x6c06cb,29,(ptr)syncPose};
    if(palette)edits[count++]={0x1104131,5,(ptr)drawPose};
    if(sweepOn){
        edits[count++]={sweep::call,5,(ptr)sweep::crowdEntry};
        edits[count++]={sweep::slot,8,(ptr)sweep::finalize,sweep::task};
    }
    if(x.jobs)for(auto s:crowd::queues){
        auto fn=x.pace?wake::dispatch:x.groups?ranges::dispatch:crowd::dispatch;
        if(animMeter::publish&&s.at==animMeter::producer)fn=animMeter::start;
        edits[count++]={s.at,5,(ptr)fn};
    }
    if(x.still)edits[count++]={crowd::still,5,(ptr)crowd::update};
    if(x.pick)edits[count++]={crowd::distance,53,nullptr};
    if(x.drop){
        edits[count++]={crowd::spin,5,(ptr)crowd::quaternion};
        edits[count++]={crowd::rotate,20,(ptr)crowd::spinPair};
    }
    if(x.area)edits[count++]={impact::gate,23,(ptr)impact::first};
    if(x.proxyBatch)for(auto site:proxy::sites)edits[count++]={site,5,(ptr)((x.insect&&site==0x4a985c)?insects::body:actorProbe::requested?actorProbe::physics:proxy::update)};
    if(x.box)edits[count++]={proxyBox::site,5,(ptr)proxyBox::transform};
    if(x.enemy)for(auto s:enemyPose::sites)edits[count++]={s,5,(ptr)((x.insect&&s==0x4a9850)?insects::pose:actorProbe::requested?actorProbe::skeleton:enemyPose::update)};
    if(x.contact){
        edits[count++]={ant::entry,5,(ptr)ant::step};
        edits[count++]={ant::query,5,(ptr)ant::collect};
    }
    if(x.collect)edits[count++]={gather::site,5,(ptr)gather::box};
    if(x.points){
        edits[count++]={targets::beginSite,5,(ptr)(x.insect?insects::open:targets::begin)};
        edits[count++]={targets::endSite,5,(ptr)(x.insect?insects::close:targets::end)};
        edits[count++]={targets::findSite,5,(ptr)targets::find};
    }
    return commitEdits(edits,count,check);
}
extern "C" __declspec(dllexport) bool EML6_Load(PluginInfo *info){
    if(!info)return false;
    *info={1,"EDF6 CrowdPose 0.9.9",0x900090000ULL};
    if(installed)return true;
    process=GetCurrentProcess();
    if(!paths())return false;
    auto flag=[](LPCWSTR key,int def){return GetPrivateProfileIntW(L"CrowdPose",key,def,iniPath)==1;};
    logging=flag(L"Logging",0);
    bool b=flag(L"Bounds",1),p=flag(L"Palette",1);
    bool cast=flag(L"Sweep",0);
    sweep::audit=flag(L"AuditOnly",0);
    sweep::exact99=cast&&flag(L"SweepExact",0);
    Extra x{flag(L"JobHelp",0),flag(L"StaticDrops",0),flag(L"PickupRange",0),flag(L"SpawnAngles",0),flag(L"AreaQueue",0),flag(L"ProxyBatch",0)};
    ant::sample=logging&&flag(L"AntSample",0);
    x.points=flag(L"StepTargets",0);
    x.contact=flag(L"AntContact",0);
    x.enemy=flag(L"EnemyPose",0);
    bool effects=flag(L"EfsBufferPool",0),compute=flag(L"ComputeInputPool",0);
    const bool leafOnly=flag(L"UmbraLeafOnly",0),visProbe=logging&&flag(L"UmbraProbe",0);
    const bool core=(b||p||cast||x.jobs||x.still||x.pick||x.drop||x.area||x.proxyBatch||x.enemy||x.contact||x.points);
    if(!flag(L"Enabled",0)||(!effects&&!compute&&!core&&!leafOnly&&!visProbe)){logline("DISABLED");return true;}
    if(!loadImage((u8*)GetModuleHandleW(L"EDF.dll")) || !support()){
        logline("REFUSED build or AVX");return false;
    }
    if(cast && !sweep::validCode()){logline("REFUSED sweep: fingerprint or conflict");cast=false;}
    if((b||p) && !verify()){logline("REFUSED pose: fingerprint or conflict");b=p=false;}
    if(x.jobs&&!crowd::poolOK()){logline("REFUSED JobHelp");x.jobs=false;}
    if(x.contact&&!ant::valid()){logline("REFUSED AntContact: build or conflict");x.contact=false;}
    targets::bridge88::enabled=x.points&&flag(L"TargetScoring",0)&&flag(L"TargetHeliBridge",0);
    if(x.points&&!targets::valid()){logline("REFUSED StepTargets: build or conflict");x.points=false;}
    targets::score87::optimize=x.points&&flag(L"TargetScoring",0);
    targets::small89=targets::score87::optimize&&flag(L"TargetSmall",0);
    targets::team90::enabled=targets::score87::optimize&&flag(L"TargetTeams",0);
    targets::team90::yield91=targets::team90::enabled&&targets::bridge88::enabled&&flag(L"TargetPartnerYield",0);
    targets::score87::probe=x.points&&logging&&flag(L"TargetScoreProbe",0);
    if(logging&&x.points&&flag(L"AIQueueProbe",0)){
        aiwatch::enabled=aiwatch::valid();
        if(!aiwatch::enabled)logline("REFUSED AIQueueProbe: layout mismatch");
    }
    if(flag(L"AntBatch",0)){
        ant::batch::enabled=x.contact&&ant::batch::valid();
        if(!ant::batch::enabled)logline("REFUSED AntBatch: requires matching world and AntContact");
    }
    if(flag(L"AntGather",0)){
        x.collect=x.contact&&ant::batch::enabled&&gather::valid();
        if(!x.collect)logline("REFUSED AntGather: requires matching collector and AntBatch");
    }
    gather::reuse=x.collect&&flag(L"AntGroupReuse",0);
    ant::comparePipeline=x.collect&&logging&&flag(L"AntCompare",0);
    ant::ownerSample=gather::reuse&&logging&&!ant::comparePipeline&&!ant::sample&&flag(L"AntReuseSample",0);
    if(ant::comparePipeline)ant::sample=false;
    ant::stepProbe=logging&&x.contact&&!ant::sample&&!ant::comparePipeline&&flag(L"AntStepProbe",0);
    if(x.enemy&&!enemyPose::valid()){logline("REFUSED EnemyPose");x.enemy=false;}
    if(flag(L"CrowdJobs",0)){
        x.groups=x.jobs;
        if(!x.groups)logline("REFUSED CrowdJobs: requires JobHelp");
    }
    if(x.still&&!crowd::stillOK()){logline("REFUSED StaticDrops");x.still=false;}
    if(x.pick&&(!crowd::distanceOK()||!__builtin_cpu_supports("sse4.1"))){logline("REFUSED PickupRange");x.pick=false;}
    if(x.drop&&!crowd::dropOK()){logline("REFUSED SpawnAngles");x.drop=false;}
    bool shared=false;
    if(x.area&&!impact::valid(&shared)){logline("REFUSED AreaQueue");x.area=false;}
    impact::areaScan=x.area&&flag(L"AreaScan",0);
    impact::areaIndex=impact::areaScan&&flag(L"AreaIndex",0);
    impact::shortScan=impact::areaScan&&flag(L"AreaShortScan",0);
    if(x.proxyBatch&&!proxy::valid()){logline("REFUSED ProxyBatch");x.proxyBatch=false;}
    if(flag(L"ProxyBox",0)){
        x.box=x.proxyBatch&&proxyBox::valid();
        if(!x.box)logline("REFUSED ProxyBox: requires matching ProxyBatch and box sites");
    }
    if(flag(L"ProxyWide",0)){
        proxy::wideEnabled=x.proxyBatch;
        proxy::wideTail=proxy::wideEnabled&&flag(L"ProxyWideTail",0);
        if(!x.proxyBatch)logline("REFUSED ProxyWide: requires ProxyBatch");
    }
    // Finish the entire 0.5.2 transaction first. Never unwind its sites
    // when an optional renderer feature is absent or incompatible.
    bool cache=flag(L"ComputeInputCache",0), compare=flag(L"FxCompare",0);
    fx::quad97::wanted=effects&&flag(L"EfsQuadExact",0);
    fx::quad97::sampling=effects&&logging&&flag(L"QuadSample",0);
    fx::probeOn=logging&&compute&&!compare&&flag(L"ComputeProbe",0);
    // Old, missing and unsupported values retain the 0.6.3 layout.
    const auto slots=GetPrivateProfileIntW(L"CrowdPose",L"ComputeLongSlots",4,iniPath);
    fx::longSlots=compute && (slots==16||slots==32)?slots:4;
    if(!core){
        logline("CrowdPose 0.9.9 render only requested");
        const bool vis=visibility::enable(leafOnly,visProbe);
        installed=((effects||compute)&&fx::installPools(effects,compute,cache,compare))||vis;
        if(installed)logline("RENDER ONLY installed");
        return installed;
    }
    proxy::repeat::enabled=proxy::wideEnabled&&flag(L"ProxyRepeat",0);
    proxy::packEnabled=proxy::wideEnabled&&flag(L"ProxyPack",0);
    const bool pack95=flag(L"ProxyRows16",0);
    proxy::matrix95::enabled=pack95&&proxy::packEnabled&&palette081::canWide()&&proxy::matrix95::family();
    proxy::lateHint=x.proxyBatch&&flag(L"ProxyLateHint",0);
    proxy::probeOn=logging&&x.proxyBatch&&flag(L"ProxyProbe",0);
    if(flag(L"SceneWake",0)){
        x.pace=x.groups&&wake::valid();
        if(!x.pace)logline("REFUSED SceneWake: prerequisites or fingerprint");
    }
    if(flag(L"InsectParallel",0)){
        x.insect=x.enemy&&x.points&&x.proxyBatch&&proxy::wideEnabled&&
                 insects::valid()&&GetActiveProcessorCount(ALL_PROCESSOR_GROUPS)>=4&&insects::init();
        if(!x.insect)logline("REFUSED InsectParallel: prerequisites or fingerprint");
    }
    if(flag(L"NodeFinish",0)){
        nodes::enabled=x.proxyBatch&&x.box&&nodes::valid();
        if(!nodes::enabled)logline("REFUSED NodeFinish: prerequisites or fingerprint");
    }
    actorProbe::requested=logging&&x.enemy&&x.proxyBatch&&!x.insect&&flag(L"ActorProbe",0);
    nodes::fast=nodes::enabled&&flag(L"NodeStream",0);
    if(nodes::enabled&&flag(L"NodeSubmit",0)){
        nodes::submitOpt=nodes::submitValid();
        if(!nodes::submitOpt)logline("REFUSED NodeSubmit: native writer changed");
    }
    enemyPose::whole=x.enemy&&flag(L"EnemyRows",0)&&palette081::canWide();
    enemyPose::rowsProbe::enabled=enemyPose::whole&&logging&&flag(L"EnemyRowProbe",0);
    palette081::wide=p&&flag(L"PaletteWide",0)&&palette081::canWide();
    palette081::small::enabled=p&&flag(L"PaletteScratch",0);
    palette081::stream=b&&flag(L"PoseStream",0);
    palette081::probe=p&&logging&&flag(L"PaletteProbe",0);
    nodes::direct=nodes::enabled&&!nodes::fast&&!nodes::submitOpt&&flag(L"NodeDirect",0);
    nodes::lead=nodes::direct&&flag(L"NodeLead",0);
    nodes::probeOn=logging&&nodes::enabled&&flag(L"NodeProbe",0);
    nodes::bodyHints=nodes::direct&&proxy::packEnabled&&flag(L"NodeBodyPrefetch",0);
    animMeter::publish=nullptr;
    ranges::pairs=x.groups&&flag(L"AnimationPairs",0);
    if(logging&&x.groups&&flag(L"AnimationProbe",0))
        animMeter::publish=x.pace?wake::dispatch:ranges::dispatch;
    impact::area080::telemetry=aiwatch::enabled&&logging;
    installed=install(b,p,cast,x);
    if(!installed)logline("REFUSED installation");
    else{
        logline("CrowdPose 0.9.9 installed");
        if(flag(L"ShaderKeyReuse",0)){
            key93::enabled=key93::install();
            logline(key93::enabled?"ACTIVE ShaderKeyReuse":"REFUSED ShaderKeyReuse: renderer already initialized, fingerprint or ownership");
        }
        const bool wantPhase=logging&&flag(L"PhysicsClock",0);
        const bool phaseOK=wantPhase&&phase92::install();
        if(wantPhase)logline(phaseOK?"ACTIVE PhysicsClock":"REFUSED PhysicsClock");
        if(logging&&flag(L"FrameBudget",0))
            logline(phaseOK&&x.points&&frame94::install()?"ACTIVE FrameBudget":"REFUSED FrameBudget: phase, target or frame owner");
        if(frame94::enabled&&flag(L"LeadMarks",0))
            logline(frame94::boundary96::install()?"ACTIVE LeadMarks fixed sites=8 marks=11":"REFUSED LeadMarks fixed timing group");
        if(lead95::requested&&flag(L"CombatInner",0))
            logline(frame94::route97::install()?"ACTIVE CombatInner sites=6":"REFUSED CombatInner timing group");
        const bool signalTime=frame94::enabled&&logging&&flag(L"RenderSignalClock",0);
        const bool longWait=flag(L"RenderEventWait",0);
        if(signalTime||longWait){
            if(frame94::sync97::install(signalTime,longWait)){
                if(signalTime)logline("ACTIVE RenderSignalClock");
                if(longWait)logline("ACTIVE RenderEventWait afterMs=4");
            }else logline("REFUSED RenderSignal timing or owner");
        }
        if(frame94::enabled&&logging&&flag(L"StepClock",0)){
            frame94::step99::enabled=true;
            logline("ACTIVE StepClock ordinal=3 cycles=1/16");
        }
        if(frame94::enabled&&logging&&flag(L"HangWatch",0)){
            const auto threshold=GetPrivateProfileIntW(L"CrowdPose",L"HangThresholdMs",3000,iniPath);
            const bool started=watch99::start(threshold);
            logline(started?"ACTIVE HangWatch thresholdMs=":"INACTIVE HangWatch thresholdMs=",watch99::limit,true);
        }
        if(flag(L"NavigationSlots",0))
            logline(nav98::install(logging&&frame94::enabled&&flag(L"NavigationClock",0),flag(L"NavigationTerrain",0))?
                "ACTIVE NavigationSlots native=1024 extra=31743":"REFUSED NavigationSlots fingerprint or ownership");
        if(nav98::terrain)logline("ACTIVE NavigationTerrain");
        const bool segments=flag(L"ParticleRing",0),packed=flag(L"ParticleSIMD",0);
        if(segments||packed){
            if(particle98::install(logging&&frame94::enabled&&flag(L"ParticleClock",0),segments,packed)){
                if(segments)logline("ACTIVE ParticleRing");
                if(packed)logline("ACTIVE ParticleSIMD");
            }else{
                if(segments)logline("REFUSED ParticleRing fingerprint, ownership or CPU");
                if(packed)logline("REFUSED ParticleSIMD fingerprint, ownership or CPU");
            }
        }
        parts97::battle98::enabled=x.area&&flag(L"AreaRowMove",0);
        if(x.area&&flag(L"AreaPartsTransfer",0))
            logline(parts97::install()?"ACTIVE AreaPartsTransfer native list":"REFUSED AreaPartsTransfer fingerprint or ownership");
        if(parts97::active&&parts97::battle98::enabled)logline("ACTIVE AreaRowMove");
        const bool ab=x.area&&flag(L"AreaBlocker",0);
        const bool ac=x.area&&logging&&frame94::enabled&&flag(L"AreaQueryClock",0);
        const bool bl=x.area&&flag(L"BombChainStack",0)&&flag(L"BlastLedger",0);
        if(ab||ac||bl)contact98::prepare();
        if(x.area&&flag(L"AreaCandidate",0))
            logline(area97::install()?"ACTIVE AreaCandidate live reader":"REFUSED AreaCandidate reader or ownership");
        if(bl)blast98::prepare();
        if(ab||ac)contact98::install(ab,ac);
        if(flag(L"BombChainStack",0))
            logline(bomb97::install()?"ACTIVE BombChainStack depth=64 reserveMiB=32":"REFUSED BombChainStack fingerprint or ownership");
        if(bl&&bomb97::enabled)
            logline(blast98::install()?"ACTIVE BlastLedger":"REFUSED BlastLedger fingerprint or ownership");
        if(x.points&&flag(L"RosterErase",0)){
            if(!roster96::capable())logline("INACTIVE RosterErase requires AVX2");
            else logline(roster96::install()?"ACTIVE RosterErase entries=4 probeMin=64":"REFUSED RosterErase roster ownership");
        }
        const bool borrow92=flag(L"MotionScratch",0),sample92=logging&&flag(L"MotionProbe",0);
        if(borrow92||sample92){
            if(motion92::install(borrow92,sample92)){
                if(borrow92)logline("ACTIVE MotionScratch");
                if(sample92)logline("ACTIVE MotionProbe sample=1/16");
            }else logline("REFUSED MotionScratch: full motion ownership or fingerprint");
        }
        const bool visReady=visibility::enable(leafOnly,visProbe);
        if(logging&&flag(L"ViewClock",0))
            logline(visReady&&!visProbe&&visibility::light94()?"ACTIVE ViewClock":"REFUSED ViewClock: requires unclaimed mode-zero call");
        if(p)piece082::enable(flag(L"PaletteRoutes",0),flag(L"PieceTranspose",0),palette081::probe&&flag(L"PieceProbe",0));
        const bool listProbe=palette081::probe&&flag(L"PieceBatchProbe",0);
        const bool wantList=p&&flag(L"PiecePassBatch",0)&&flag(L"PieceTranspose",0)&&
                            !(palette081::probe&&flag(L"PieceProbe",0));
        pieceBatch::pass83::bridge85::enabled=wantList&&flag(L"DrawBridge",0);
        pieceBatch::pass83::geometry=wantList&&flag(L"PieceGeometry",0);
        const bool lists=pieceBatch::configure(listProbe,wantList);
        pieceBatch::routeProbe90=lists&&listProbe&&flag(L"DrawRouteProbe",0);
        if(pieceBatch::routeProbe90)logline("ACTIVE DrawRouteProbe sample=1/2048");
        pieceBatch::pass83::material91::enabled=pieceBatch::routeProbe90&&flag(L"MaterialProbe",0);
        if(pieceBatch::pass83::material91::enabled)logline("ACTIVE MaterialProbe");
        if(wantList)logline(lists?"ACTIVE PiecePassBatch":!pieceBatch::pass83::drawSitesOK()?"NATIVE PiecePassBatch draw filter":"REFUSED PiecePassBatch: list or material changed");
        if(lists&&pieceBatch::pass83::geometry)logline("ACTIVE PieceGeometry");
        if(listProbe)logline((lists||pieceBatch::install())?"ACTIVE PieceBatchProbe sample=1/128":"REFUSED PieceBatchProbe: list changed");
        const bool watchShots=logging&&flag(L"ShotQueryProbe",0);
        const bool shotsReady=watchShots&&projectileWatch::install();
        if(watchShots)logline(shotsReady?"ACTIVE ShotQueryProbe sample=1/128":"REFUSED ShotQueryProbe: conflict");
        post::enable(flag(L"PostDecode",0),flag(L"ClingReuse",0));
        fx::installPools(effects,compute,cache,compare);
        if(ant::batch::enabled)logline("ACTIVE AntBatch");
        if(gather::reuse)logline("ACTIVE AntGroupReuse");
        if(ant::ownerSample)logline("ACTIVE AntReuseSample");
        if(ant::stepProbe)logline("ACTIVE AntStepProbe sample=1/256");
        if(flag(L"BulletGroups",0)){
            bullet::expandOn=flag(L"BulletExpand",0);
            bool g=false;
            if(flag(L"BulletOwner",0)){
                namespace owner=bullet::owner83;
                owner::classes=flag(L"BulletClass",0);
                owner::allowAbsent=owner::classes&&flag(L"BulletStaticType",0);
                owner::observe=shotsReady&&flag(L"OwnerProbe",0);
                g=owner::install();
                if(g){
                    logline("ACTIVE BulletOwner");
                    if(owner::classes)logline("ACTIVE BulletClass primary");
                    else if(flag(L"BulletClass",0))logline("NATIVE BulletClass runtime");
                    if(owner::classes&&owner::allowAbsent)logline("ACTIVE BulletStaticType");
                    if(owner::observe){shotProfile::routes=true;logline("ACTIVE OwnerProbe sample=light");}
                }else logline("REFUSED BulletOwner: fingerprint or transaction");
            }
            if(!g)g=bullet::installGroups();
            logline(g?"ACTIVE BulletGroups":"REFUSED BulletGroups");
            if(g&&bullet::expandOn)logline("ACTIVE BulletExpand");
        }
        if(flag(L"BulletLayers",0)){
            bullet::sample=logging&&flag(L"BulletSample",0);
            bullet::earlyExit=flag(L"BulletEarlyExit",0);
            bullet::compactOn=flag(L"BulletCompact",0);
            bullet::tinyOn=flag(L"BulletTiny",0);
            bullet::emptyOnly=bullet::tinyOn&&flag(L"BulletTinyEmptyOnly",0);
            bullet::pairRoom=bullet::tinyOn&&!bullet::emptyOnly&&flag(L"BulletTinyPair",0);
            bullet::shortProbe::enabled=bullet::tinyOn&&bullet::sample&&flag(L"TinyPathProbe",0);
            bullet::runsOn=flag(L"BulletRuns",0);
            if(bullet::earlyExit&&flag(L"BulletNativeGrowth",0)){
                bullet::nativeGrowth=bullet::growthOK();
                if(!bullet::nativeGrowth)logline("REFUSED BulletNativeGrowth: using segmented fallback");
            }
            if(bullet::installLayers()){
                logline(bullet::sample?"ACTIVE BulletLayers sampled":"ACTIVE BulletLayers");
                if(bullet::earlyExit)logline("ACTIVE BulletEarlyExit min=256 interval=64");
                if(bullet::nativeGrowth)logline("ACTIVE BulletNativeGrowth min=4");
                if(bullet::compactOn)logline("ACTIVE BulletCompact");
                if(bullet::tinyOn)logline("ACTIVE BulletTiny");
                if(bullet::emptyOnly)logline("ACTIVE BulletTinyEmptyOnly");
                if(bullet::pairRoom)logline("ACTIVE BulletTinyPair");
                if(bullet::shortProbe::enabled)logline("ACTIVE TinyPathProbe sample=1/128");
                if(bullet::runsOn)logline("ACTIVE BulletRuns");
            }else logline("REFUSED BulletLayers");
        }
        if(x.collect)logline(ant::comparePipeline?"ACTIVE AntGather compare":"ACTIVE AntGather");
        if(x.points)logline("ACTIVE StepTargets");
        if(x.points&&targets::score87::optimize)logline("ACTIVE TargetScoring");
        if(x.points&&targets::small89)logline("ACTIVE TargetSmall");
        if(x.points&&targets::team90::enabled)logline("ACTIVE TargetTeams");
        if(x.points&&targets::team90::yield91)logline("ACTIVE TargetPartnerYield");
        if(x.points&&targets::bridge88::enabled)logline("ACTIVE TargetHeliBridge");
        if(x.points&&targets::score87::probe)logline("ACTIVE TargetScoreProbe");
        if(aiwatch::enabled)logline("ACTIVE AIQueueProbe read only");
        if(x.insect)logline("ACTIVE InsectParallel auto min=96 block=12");
        if(x.contact)logline(ant::sample?"ACTIVE AntContact sampled":"ACTIVE AntContact");
        if(palette081::small::enabled)logline("ACTIVE PaletteScratch max=",palette081::small::limit,true);
        if(nodes::enabled)logline("ACTIVE NodeFinish");
        if(nodes::direct)logline("ACTIVE NodeDirect");
        if(nodes::lead)logline("ACTIVE NodeLead current only");
        if(nodes::bodyHints)logline("ACTIVE NodeBodyPrefetch spread=1 min=16 max=64");
        if(nodes::probeOn&&!nodes::submitOpt&&flag(L"NodeWorldProbe",0)){
            Edit point{nodes::flow::site,5,(ptr)nodes::flow::observe};
            nodes::flow::enabled=nodes::flow::valid()&&commitEdits(&point,1,nodes::flow::valid);
            nodes::flow::branch92::enabled=nodes::flow::enabled&&flag(L"NodeBranchProbe",0);
            if(nodes::flow::branch92::enabled)logline("ACTIVE NodeBranchProbe sample=1/8 of NODE_WORLD changed");
            logline(nodes::flow::enabled?"ACTIVE NodeWorldProbe sample=1/2048":"REFUSED NodeWorldProbe: native writer changed");
        }
        if(nodes::fast)logline("ACTIVE NodeStream");
        if(nodes::submitOpt)logline("ACTIVE NodeSubmit");
        if(nodes::probeOn)logline("ACTIVE NodeProbe");
        if(flag(L"SilkGroups",0)){
            silk::sample=logging&&flag(L"BulletSample",0);
            silk::probeOn=logging&&flag(L"SilkProbe",0);
            logline(silk::install()?"ACTIVE SilkGroups":"REFUSED SilkGroups");
        }
        // Install strictly after validation of all original query users.
        if(shotsReady&&flag(L"ShotShapeProbe",0))
            logline(shotProfile::install()?"ACTIVE ShotShapeProbe sample=1/512":"REFUSED ShotShapeProbe: conflict");
        if(flag(L"MechanicalPose",0)){
            bool ok=x.enemy&&x.proxyBatch&&mechanical::install();
            logline(ok?"ACTIVE MechanicalPose":"REFUSED MechanicalPose");
        }
        bool canObserve=false;
        if(actorProbe::requested){
            const bool ok=actorProbe::install();canObserve=ok;
            logline(ok?"ACTIVE ActorProbe sample=1/256":"REFUSED ActorProbe: dispatch changed");
            if(ok&&flag(L"HumanProbe",0)){
                const bool stages=actorProbe::detail84::install();
                logline(stages?"ACTIVE HumanProbe nested=1/256":"REFUSED HumanProbe: native stages changed");
                if(stages&&flag(L"HeadStageProbe",0))
                    logline(actorProbe::detail84::head85::install()?"ACTIVE HeadStageProbe same samples":"REFUSED HeadStageProbe: history or propagation changed");
            }
        }
        {
            namespace f=actorProbe::foot86;
            f::gap89::enabled=x.proxyBatch&&flag(L"MatrixGap",0);
            f::optimize=x.proxyBatch&&flag(L"InfantryMatrix",0);
            f::observe=canObserve&&flag(L"InfantryProbe",0);
            if(f::optimize||f::observe){
                if(!f::install()){
                    f::optimize=f::observe=false;
                    logline("REFUSED InfantryMatrix: native context changed");
                }else{
                    if(f::optimize)logline("ACTIVE InfantryMatrix");
                    if(f::optimize&&x.points&&flag(L"InfantryDispatch",0))
                        logline(f::ai88::install()?"ACTIVE InfantryDispatch":"REFUSED InfantryDispatch: AI dispatch changed");
                    if(f::observe)logline("ACTIVE InfantryProbe sample=1/256");
                }
            }
        }
        if(x.points&&logging&&flag(L"InfantryAimProbe",0))
            logline(aim87::install()?"ACTIVE InfantryAimProbe":"REFUSED InfantryAimProbe: sites changed");
        if(canObserve&&flag(L"SupportProbe",0)){
            logline(actorProbe::ground87::install()?"ACTIVE SupportProbe sample=1/256":"REFUSED SupportProbe: sites changed");
        }
        {
            namespace z=actorProbe::berserk87;
            z::optimize=x.proxyBatch&&flag(L"BerserkerMatrix",0);
            z::prefetch90=z::optimize&&flag(L"BerserkerPrefetch",0);
            z::probe=logging&&flag(L"BerserkerProbe",0);
            z::balance91=z::prefetch90&&z::probe&&flag(L"PrefetchBalance",0);
            z::rows98::enabled=z::optimize&&flag(L"BerserkerRows",0);
            z::rows98::wide=z::rows98::enabled&&z::rows98::supported();
            z::rows98::clock=z::rows98::enabled&&!z::probe&&logging&&frame94::enabled&&flag(L"BerserkerRowsClock",0);
            z::rows98::ahead=z::rows98::enabled&&flag(L"BerserkerAhead",0);
            z::rows98::details=z::rows98::clock&&flag(L"BerserkerCost",0);
            if(z::optimize||z::probe){
                if(z::install()){
                    if(z::optimize)logline("ACTIVE BerserkerMatrix");
                    if(z::rows98::enabled)logline(z::rows98::wide?"ACTIVE BerserkerRows avx512":"ACTIVE BerserkerRows avx");
                    if(z::rows98::clock)logline("ACTIVE BerserkerRowsClock");
                    if(z::rows98::ahead)logline("ACTIVE BerserkerAhead");
                    if(z::rows98::details)logline("ACTIVE BerserkerCost");
                    if(z::prefetch90)logline("ACTIVE BerserkerPrefetch");
                    if(z::balance91)logline("ACTIVE PrefetchBalance");
                    if(z::probe)logline("ACTIVE BerserkerProbe sample=1/64");
                }else{
                    z::rows98::ahead=z::rows98::details=false;
                    z::rows98::clock=z::rows98::wide=z::rows98::enabled=false;
                    z::balance91=z::prefetch90=z::optimize=z::probe=false;
                    logline("REFUSED BerserkerMatrix: actor, context or dependency changed");
                }
            }
        }
        if(actorProbe::foot86::gap89::enabled&&(actorProbe::foot86::optimize||actorProbe::berserk87::optimize))
            logline("ACTIVE MatrixGap");
        const bool humanOn=flag(L"HumanTarget",0),humanProbe=logging&&flag(L"HumanTargetProbe",0);
        if(humanOn||humanProbe){
            target084::lockEnabled=humanOn&&flag(L"HumanTargetLock",0);
            if(target084::install(humanOn,humanProbe)){
                if(humanOn)logline("ACTIVE HumanTarget");
                if(target084::lockEnabled)logline(target084::plainMath()?"ACTIVE HumanTargetLock":"NATIVE HumanTargetLock unrecognized math");
                if(humanProbe)logline("ACTIVE HumanTargetProbe");
            }else logline("REFUSED HumanTarget: visitor changed");
        }
        const bool history=flag(L"HumanHistory",0),historyProbe=canObserve&&flag(L"HumanHistoryProbe",0);
        if(history||historyProbe){
            if(history085::install(history,historyProbe)){
                if(history)logline("ACTIVE HumanHistory");
                if(historyProbe)logline("ACTIVE HumanHistoryProbe");
            }else logline("REFUSED HumanHistory: angle sites changed");
        }
        if(x.enemy)logline("ACTIVE EnemyPose");
        if(enemyPose::whole)logline("ACTIVE EnemyRows avx512");
        if(enemyPose::rowsProbe::enabled)logline("ACTIVE EnemyRowProbe sample=1/128");
        if(x.groups)logline("ACTIVE CrowdJobs");
        if(ranges::pairs)logline("ACTIVE AnimationPairs");
        if(animMeter::publish)logline(animMeter::install()?"ACTIVE AnimationProbe":"REFUSED AnimationProbe: join conflict");
        ranges::meter::enabled=animMeter::enabled&&x.groups&&flag(L"WorkerProbe",0);
        if(ranges::meter::enabled)logline("ACTIVE WorkerProbe jobs=1/64");
        if(x.groups&&flag(L"AnimationQuat",0)){
            anim082::rows::enabled=flag(L"AnimationRows",0);
            if(anim082::install()){
                logline("ACTIVE AnimationQuat");
                if(anim082::rows::enabled)logline("ACTIVE AnimationRows live actors");
            }else logline("REFUSED AnimationQuat: version or conflict");
        }
        if(x.pace)logline("ACTIVE SceneWake");
        if(proxy::wideEnabled)logline("ACTIVE ProxyWide");
        if(proxy::wideTail)logline("ACTIVE ProxyWideTail");
        if(proxy::packEnabled)logline("ACTIVE ProxyPack");
        if(pack95)logline(proxy::matrix95::enabled?"ACTIVE ProxyRows16 min=16 max=22":"INACTIVE ProxyRows16 CPU or profile, original path");
        if(proxy::lateHint)logline("ACTIVE ProxyLateHint min=8");
        if(proxy::probeOn)logline("ACTIVE ProxyProbe sample=1/256");
        if(proxy::repeat::enabled)logline("ACTIVE ProxyRepeat");
        if(x.drop){
            auto thread=CreateThread(nullptr,0,crowd::init,nullptr,0,nullptr);
            if(thread){CloseHandle(thread);logline("SpawnAngles initializing");}
            else logline("SpawnAngles fallback");
        }
        if(x.proxyBatch){
            logline("ACTIVE ProxyBatch");
            if(x.box)logline("ACTIVE ProxyBox");
            if(flag(L"ProxyParallel",0)){
                proxy::initialize();
                logline(proxy::aux.work?"ProxyParallel ready":"ProxyParallel unavailable");
            }
        }
        if(x.area){
            logline("ACTIVE AreaQueue");
            if(impact::areaScan)logline("ACTIVE AreaScan");
            if(impact::shortScan)logline("ACTIVE AreaShortScan");
            if(impact::areaIndex)logline("ACTIVE AreaIndex");
            logline(shared?"AreaQueue 0.9.9: SwarmPerf 1.0.1 layout recognized":"AreaQueue 0.9.9: stock collector at load");
        }
        if(x.jobs)logline("ACTIVE JobHelp");
        if(x.still)logline("ACTIVE StaticDrops");
        if(x.pick)logline("ACTIVE PickupRange");
        if(b)logline("ACTIVE Bounds");
        if(p)logline("ACTIVE Palette");
        if(palette081::wide)logline("ACTIVE PaletteWide avx512f min=16");
        else if(p&&flag(L"PaletteWide",0))logline("PaletteWide fallback AVX");
        if(palette081::stream)logline("ACTIVE PoseStream");
        if(palette081::probe)logline("ACTIVE PaletteProbe sample=2/256");
        if(cast&&sweep::exact99)logline("ACTIVE SweepExact");
        if(cast)logline(sweep::audit?"ACTIVE Sweep audit only":"ACTIVE Sweep");
    }
    return installed;
}
