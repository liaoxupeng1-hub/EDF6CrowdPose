#define FIXTURE
#include "../src/plugin.cpp"
#include <cassert>
#include <random>
#include <algorithm>
#include <vector>
#include <chrono>
static unsigned count,uploads;
static u8 result[49152];
static void fake(void* self,void* buf,unsigned a,void* b,void* data,unsigned x,unsigned y){
    assert(self && buf==result && !a && !b && !x && !y && count<=1024);
    ++uploads;memcpy(result,data,count*48);
}
static void stock(u8* s){
    Sync(base+0x11005e0)(s);Sync(base+0x1100f10)(s);Sync(base+0x11005e0)(s);
}
template<typename T>void put(u8* s,int k,T v){memcpy(s+k,&v,sizeof v);}
template<typename T>T bridge(int off){return reinterpret_cast<T>(base+off+5+get<int>(base,off+1));}
alignas(32) static u8 sk[256],saved[256],want[256],model[272],rec[272*1025],dst[65536+64],old[65536+64],ref[65536+64],expected[49152];
static void* gfx[49],*obj[]{gfx},*ctx[]{nullptr,obj},*list[]{nullptr,dst};
static void run(Sync opt,Draw packed){
    std::mt19937 gen(1357);
    auto randomize=[&](u8* s,int n,bool unusual){
        for(int i=0;i<n;i+=4){
            float value=(int(gen()%65537)-32768)*0.00012345f;
            put(s,i,value);
            if(unusual && gen()%20==0)put(s,i,unsigned(0x7fc00000|(gen()&65535)));
            if(unusual && gen()%35==0)put(s,i,0x7f800000u);
        }
    };
    for(int t=0;t<1200;t++){
        count=t<6?unsigned(t):t%31==0?1024:gen()%280+1;
        randomize(sk,sizeof sk,false);
        randomize(rec,count*272,t%6==0);
        randomize(dst,sizeof dst,t%7==0);
        for(unsigned i=0;i<count;i++)rec[i*272+9]=t%11?gen()%2:0;
        model[240]=t%17==0 && count>0;
        put(model,244,0);put(model,72,t%2);
        put(sk,0,model);put(sk,16,rec);put(sk,32,u64(count));put(sk,48,dst);
        static void* resource=result;put(sk,80,&resource);sk[176]=t%13!=0;
        memcpy(saved,sk,256);memcpy(old,dst,sizeof dst);
        stock(sk);memcpy(want,sk,256);memcpy(ref,dst,sizeof dst);
        memcpy(sk,saved,256);memcpy(dst,old,sizeof dst);
        opt(sk);
        if(memcmp(sk,want,256)||memcmp(dst,ref,sizeof dst)){
            for(int i=0;i<256;i++)if(sk[i]!=want[i])printf("sync %d byte %d got %02x expected %02x\n",t,i,sk[i],want[i]);
            abort();
        }
        uploads=0;
        Draw(base+0x11009a0)(sk,ctx,(u8*)list,nullptr);
        assert(uploads==(count?1u:0u));memcpy(expected,result,count*48);
        memset(result,0xcc,sizeof result);uploads=0;
        packed(sk,ctx,(u8*)list,nullptr);
        assert(uploads==(count?1u:0u));
        if(memcmp(result,expected,count*48)){
            for(unsigned i=0;i<count*48;i++)if(result[i]!=expected[i]){
                printf("palette %d byte %u got %02x expected %02x\n",t,i,result[i],expected[i]);break;
            }
            abort();
        }
    }
    puts("PASS 1200 native vs patched pose, bounds, palette bytes and upload count (mock graphics endpoint)");
    // Streaming microbench, independent records, no graphics driver or gameplay.
    for(unsigned n:{42u,192u}){
        count=n;
        constexpr int models=512;
        std::vector<u8> data(n*272*models),output(n*64*models);
        randomize(data.data(),int(data.size()),false);
        for(unsigned j=0;j<n*models;j++)data[j*272+9]=j%3!=0;
        put(sk,32,u64(n));model[240]=0;
        for(int kind=0;kind<2;++kind){
            double times[2][7]{};
            for(int t=0;t<7;t++)for(int k=0;k<2;k++){
                int variant=(k+t)%2;
                auto sync=variant?opt:stock;
                Draw draw=variant?packed:Draw(base+0x11009a0);
                auto start=std::chrono::steady_clock::now();
                for(int loop=0;loop<24;loop++)for(int i=0;i<models;i++){
                    put(sk,16,data.data()+i*n*272);
                    list[1]=output.data()+i*n*64;
                    put(sk,48,list[1]);sk[176]=1;
                    if(kind)draw(sk,ctx,(u8*)list,nullptr);
                    else sync(sk);
                }
                times[variant][t]=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
            }
            for(auto &a:times)std::sort(a,a+7);
            printf("Synthetic %u bones %s 512x24 median ms stock %.4f plugin %.4f\n",n,kind?"palette":"sync",times[0][3],times[1][3]);
        }
    }
}
#include "sweep.inc"
#include "new.inc"
#include "impact.inc"
#include "proxy.inc"
#include "compat.inc"
#include "large.inc"
#include "tail064.inc"
int wmain(int argc,wchar_t** argv){
    setvbuf(stdout,nullptr,_IONBF,0);
    assert((argc==2||argc==3) && support());
    auto lib=LoadLibraryW(L"build\\smoke.dll");
    assert(lib);
    auto symbol=GetProcAddress(lib,"EML6_Load");
    decltype(&EML6_Load) load;
    memcpy(&load,&symbol,8);PluginInfo info{};
    if(argc==3){
        process=GetCurrentProcess();
        // Inert mapping, no game startup, network, files or actual world.
        HMODULE pe=LoadLibraryExW(argv[1],nullptr,DONT_RESOLVE_DLL_REFERENCES);
        assert(pe && GetModuleHandleW(L"EDF.dll")==pe && loadImage((u8*)pe));
        DWORD prot,tmp;
        assert(VirtualProtect(base+0x1755000,0x2000,PAGE_READWRITE,&prot));
        areaTest::imports();checks::imports();
        assert(VirtualProtect(base+0x1755000,0x2000,prot,&tmp));
        assert(impact::valid()&&proxy::valid()&&crowd::poolOK()&&verify()&&sweep::validCode());
        areaTest::remember();
        bool box=wcsstr(argv[2],L"no-box")==nullptr;
        bool legacy=!wcscmp(argv[2],L"legacy");
        bool witness=!wcscmp(argv[2],L"witness");
        bool targetConflict=!wcscmp(argv[2],L"targets-conflict");
        bool gatherConflict=!wcscmp(argv[2],L"gather-conflict");
        if(gatherConflict){u8 b=base[0x109da0]^1;checks::patchTail(0x109da0,&b,1);}
        bool batchConflict=!wcscmp(argv[2],L"batch-conflict");
        if(targetConflict){u8 b=base[0x54a3b0]^1;checks::patchTail(0x54a3b0,&b,1);}
        if(batchConflict){u8 b=base[0xdab360]^1;checks::patchTail(0xdab360,&b,1);}
        bool antOnlyConflict=!wcscmp(argv[2],L"ant-conflict");
        if(antOnlyConflict){u8 badByte=base[0x108310]^1;checks::patchTail(0x108310,&badByte,1);}
        bool collision=!wcscmp(argv[2],L"collision");
        if(witness)assert(WritePrivateProfileStringW(L"CrowdPose",L"Logging",L"1",L".\\build\\smoke.ini"));
        if(collision){
            u8 altered=base[0x1100010]^1;
            checks::patchTail(0x1100010,&altered,1);
        }
        bool after=wcsstr(argv[2],L"after")!=nullptr,before=wcsstr(argv[2],L"before")!=nullptr,bad=!wcscmp(argv[2],L"conflict");
        assert(proxyBox::valid());
        if(!box)assert(WritePrivateProfileStringW(L"CrowdPose",L"ProxyBox",L"0",L".\\build\\smoke.ini"));
        if(legacy)for(auto name:{L"NodeFinish",L"SilkGroups",L"MechanicalPose",L"AntGroupReuse",L"BulletLayers",L"BulletGroups",L"ProxyRepeat",L"SceneWake",L"InsectParallel",L"EnemyPose",L"ProxyWide",L"CrowdJobs",L"AntContact",L"AntBatch",L"StepTargets",L"AntGather",L"EfsBufferPool",L"ComputeInputPool",L"ComputeInputCache"})
            assert(WritePrivateProfileStringW(L"CrowdPose",name,L"0",L".\\build\\smoke.ini"));
        if(before||bad){
            compatTest::attach();compatTest::reject();
            if(bad)compatTest::filter[40]^=1;
        }
        assert(load && load(&info) && info.version==1 && info.pluginVersion==0x900090000ULL && load(&info));
        assert(!impact::valid()&&!verify()&&!crowd::poolOK()&&!sweep::validCode()&&crowd::distanceOK()&&crowd::stillOK()&&crowd::dropOK());
        for(auto s:proxy::sites)assert(bridge<Sync>(s)!=Sync(base+0x6ed800));
        assert((bridge<ptr>(proxyBox::site)!=base+0x652f0)==box);
        assert((bridge<ptr>(ant::entry)==base+0x6ca190)==(legacy||antOnlyConflict));
        assert((bridge<ptr>(ant::query)==base+0x108310)==(legacy||antOnlyConflict));
        assert((bridge<ptr>(targets::beginSite)==base+0xdac5b0)==(targetConflict||legacy));
        assert((bridge<ptr>(targets::endSite)==base+0xdb04b0)==(targetConflict||legacy));
        assert((bridge<ptr>(targets::findSite)==base+0x5e0f20)==(targetConflict||legacy));
        assert((bridge<ptr>(gather::site)==base+0x11a70b0)==(legacy||antOnlyConflict||batchConflict||gatherConflict));
        assert((bridge<ptr>(bullet::addSite)==base+0x109da0)==(legacy||batchConflict||gatherConflict));
        assert((bridge<ptr>(bullet::oneSite)==base+0x1079d0)==legacy);
        for(auto site:bullet::twoSites)assert((bridge<ptr>(site)==base+0x2359c0)==legacy);
        assert((bridge<ptr>(silk::site)==base+0x11a70b0)==(legacy||gatherConflict||batchConflict));
        auto machines=[&]{
            for(auto& s:mechanical::sites){
                assert((bridge<ptr>(s.pose)==base+0x1100b90)==(legacy||collision));
                assert((bridge<ptr>(s.body)==base+0x6ed800)==(legacy||collision));
            }
        };
        machines();
        if(gatherConflict)puts("PASS collector mismatch disables AntGather and BulletGroups; layer filtering remains");
        if(targetConflict)puts("PASS target signature conflict leaves three target calls original");
        if(batchConflict)puts("PASS changed body property method preserves AntContact entry");
        if(antOnlyConflict)puts("PASS foreign narrow-phase change disables both ant hooks only");
        if(box)puts("PASS optional ProxyBox active");
        if(bad){
            assert(!enemyPose::valid());
            assert(match(impact::gate,areaTest::original,23));
            assert(!swarm::collector(nullptr));
            compatTest::filter[40]^=1;compatTest::intact();
            puts("PASS damaged filter skipped AreaQueue, other entry points active");
            return 0;
        }
        if(after)compatTest::attach();
        assert((bridge<ptr>(fx::beginCall)!=base+fx::beginFn)==!legacy);
        assert((bridge<ptr>(fx::temporary)!=base+fx::makeRva)==!legacy);
        for(auto& route:fx::families){
            assert((get<ptr>(base,route.slot)!=base+route.entry)==!legacy);
            for(auto s:route.buffer)assert((bridge<ptr>(s)!=base+fx::makeRva)==!legacy);
        }
        if(before||after){
            compatTest::intact();
            for(auto site:post::decodeSites)assert(bridge<ptr>(site)!=base+0xdd2480);
            for(auto site:post::lookups)assert(bridge<ptr>(site)==base+0x11ad2e0);
            assert(post::sharedOK());
            puts("PASS SwarmPerf with all three listener decode calls, original Cling lookups, shared math untouched");
            assert(bridge<ptr>(silk::site)!=base+0x11a70b0);
            machines();
            puts("PASS independent spider and four mechanical pairs retained with SwarmPerf");
            assert(bridge<ptr>(bullet::addSite)!=base+0x109da0&&bridge<ptr>(bullet::oneSite)!=base+0x1079d0);
            assert(crowd::sig(0x109da0,610,0x4ce67c75));
            puts("PASS native shared collector intact with SwarmPerf and bullet transactions");
            puts(before?"PASS SwarmPerf installer first":"PASS CrowdPose installer first");
        }
        puts("PASS release EML6_Load twice, shipped INI, pose/scene/sweep/proxy/area installed and pickups untouched");
        if(!wcscmp(argv[2],L"queue")){areaTest::run(true);return 0;}
        if(collision){
            for(auto s:enemyPose::sites)assert(bridge<ptr>(s)==base+0x1100b90);
            assert(!match(impact::gate,areaTest::original,23));
            puts("PASS foreign skeleton edit disables EnemyPose only, original calls preserved");
        }else if(legacy){
            assert(enemyPose::valid());
            puts("PASS baseline layout, all new options disabled");
        }else liveTest::checkPose(true,!wcscmp(argv[2],L"production"));
        areaTest::run(true);
        proxyTest::run(true);
        if(legacy||witness||!wcscmp(argv[2],L"production"))checks::exercise(!legacy,true);
        return 0;
    }
    assert(load && load(&info) && info.version==1 && !load(nullptr));
    assert(WritePrivateProfileStringW(L"CrowdPose",L"Enabled",L"1",L".\\build\\smoke.ini"));
    assert(!load(&info));FreeLibrary(lib);
    process=GetCurrentProcess();
    auto f=_wfopen(argv[1],L"rb");
    auto img=(u8*)VirtualAlloc(nullptr,0x22ce000,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE);
    assert(f && img && fread(img,1,4096,f)==4096 && loadImage(img));
    auto nt=(IMAGE_NT_HEADERS64*)(img+get<u32>(img,60));
    auto section=IMAGE_FIRST_SECTION(nt);
    for(int i=0;i<nt->FileHeader.NumberOfSections;i++,section++){
        if(!section->SizeOfRawData)continue;
        assert(section->VirtualAddress+u64(section->SizeOfRawData)<=imageSize);
        fseek(f,section->PointerToRawData,SEEK_SET);
        assert(fread(img+section->VirtualAddress,1,section->SizeOfRawData,f)==section->SizeOfRawData);
    }
    fclose(f);
    assert(verify());
    for(auto c:gates){img[c.r]^=1;assert(!install(true,true));img[c.r]^=1;}
    put(img,sweep::slot,img+sweep::task);
    put(img,ant::antVT-8,img+0x1c6d988);
    put(img,ant::antVT+40,img+0x40ae80);
    put(img,ant::antVT+56,img+0x40a5c0);
    put(img,0x17be120+40,img+0x438ad0);
    put(img,0x17be120+360,img+0x332cd0);
    put(img,ant::antVT+360,img+0x332cd0);
    put(img,0x17c2950,img+0x54a3b0);put(img,0x17d7210,img+0x5e2cc0);
    put(img,0x18bc9c0+0x68,img+0xdac200);put(img,0x18bc9c0+0xe8,img+0xdab360);
    put(img,0x1768f40,img+0x109da0);put(img,0x18bc9c0+0x1b8,img+0xe4d260);
    assert(sweep::validCode());
    for(auto a:{sweep::call,sweep::slot,sweep::task,sweep::target}){
        img[a]^=1;assert(!install(true,true,true));img[a]^=1;
    }
    checks::imports();
    areaTest::imports();areaTest::remember();
    Extra all{true,true,true,true,true,true,true,true,true,true,true,true};
    all.insect=true;all.pace=true;
    ant::batch::enabled=true;
    assert(insects::valid()&&wake::valid());
    for(auto g:{0x1199402,0x1195f20,0x40ae80,0x438ad0,0x332cd0,0x17be120+40,0x17be120+360,0x17bb798+360,0x65f80,0x65b90}){
        img[g]^=1;assert(!install(true,true,true,all));img[g]^=1;
    }
    assert(ant::batch::valid()&&targets::valid()&&gather::valid());
    for(auto g:gather::signatures){img[g.r]^=1;assert(!install(true,true,true,all));img[g.r]^=1;}
    for(auto g:targets::sigs){img[g.at]^=1;assert(!install(true,true,true,all));img[g.at]^=1;}
    for(auto g:ant::batch::signatures){img[g.r]^=1;assert(!install(true,true,true,all));img[g.r]^=1;}
    assert(ant::valid());
    for(auto s:ant::signatures){
        img[s.r]^=1;assert(!install(true,true,true,all));img[s.r]^=1;
    }
    for(auto r:{ant::entry,ant::query,ant::antVT+40,0x2039d70UL}){
        img[r]^=1;assert(!install(true,true,true,all));img[r]^=1;
    }
    assert(enemyPose::valid());
    for(auto r:{enemyPose::sites[0],enemyPose::sites[1],enemyPose::sites[2],0x1100b90UL,0x1100010UL}){
        img[r]^=1;assert(!install(true,true,true,all));img[r]^=1;
    }
    assert(proxy::valid());
    for(auto r:{proxy::sites[0],proxy::sites[1],proxy::sites[2],0x511c0UL,0x6ed800UL,0x109b80UL,proxyBox::site,0x652f0UL,0x1c36a90UL}){
        img[r]^=1;assert(!install(true,true,true,all));img[r]^=1;
    }
    assert(impact::valid());
    for(auto r:{impact::gate,0x542fd4UL,0x542860UL}){
        img[r]^=1;assert(!install(true,true,true,all));img[r]^=1;
    }
    assert(crowd::poolOK() && crowd::stillOK() && crowd::distanceOK() && crowd::dropOK());
    for(auto s:crowd::queues){img[s.at]^=1;assert(!install(true,true,true,all));img[s.at]^=1;}
    for(auto s:{crowd::still,crowd::distance,crowd::spin,crowd::rotate}){
        img[s]^=1;assert(!install(true,true,true,all));img[s]^=1;
    }
    DWORD oldProt;
    assert(VirtualProtect(img,imageSize,PAGE_READONLY,&oldProt));
    assert(VirtualProtect(img+0x1000,0x17534dc,PAGE_EXECUTE_READ,&oldProt));
    for(auto off:{0x11005e0,0x113f860,0x113d240,0x12d8700,0x6c06cb,0x1104131})
        assert(VirtualProtect(img+off,8,PAGE_EXECUTE_READ,&oldProt));
    assert(FlushInstructionCache(process,img,imageSize));
    sweep::exact99=true;
    testcast::edges();
    testcast::differential();
    checks::ranges(false);
    for(fail=1;fail<=38;fail++)assert(!install(true,true,true,all)&&verify()&&sweep::validCode()&&impact::valid()&&proxy::valid()&&proxyBox::valid()&&enemyPose::valid()&&ant::valid()&&targets::valid()&&ant::batch::valid()&&gather::valid()&&crowd::poolOK()&&crowd::stillOK()&&crowd::distanceOK()&&crowd::dropOK());
    fail=-1;assert(install(true,true,true,all)&&!install(true,true,true,all));
    liveTest::coverage();liveTest::checkPose(false);liveTest::wideCheck();
    tail064::check();
    proxy::wideTail=true;
    liveTest::wideCheck();
    proxy::wideEnabled=true;
    areaTest::run();
    proxyTest::run();
    checks::ranges(true);
    checks::boxes();
    checks::angles();
    checks::exercise();
    testcast::integration();
    puts("PASS loader disabled/missing game, 85 original + 10 new conflicts, 38 rollback points and reinstall refusal");
    gfx[48]=(void*)fake;
    run(bridge<Sync>(0x6c06cb),bridge<Draw>(0x1104131));
    return 0;
}
