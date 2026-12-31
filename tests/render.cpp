// Render-only harness. Use an inert mapping of the supported DLL. The
// original resource factory/constructors, reference owners and destructor
// execute against WARP, not a dummy buffer. Replace only the scene/caller
// bodies after EML6_Load so the harness can drive each installed adapter.
#define FIXTURE
#include "../src/plugin.cpp"
#include <cassert>
#include <vector>
#include <cstring>
#include <thread>
#include <string>
#include <d3dcompiler.h>
namespace checkfx {
using namespace fx;
static void require(HRESULT hr){
    if(FAILED(hr)){printf("HRESULT %08lx\n",static_cast<unsigned long>(hr));abort();}
}
template<class T> static void set(u8* where,T val){memcpy(where,&val,sizeof val);}
template<class T> static void patch(u32 r,T val){
    DWORD old,tmp;assert(VirtualProtect(base+r,sizeof val,PAGE_EXECUTE_READWRITE,&old));
    set(base+r,val);
    assert(VirtualProtect(base+r,sizeof val,old,&tmp)&&FlushInstructionCache(process,base+r,sizeof val));
}
static void caller(u32 r,ptr fn){
    DWORD old,tmp;
    assert(VirtualProtect(base+r,14,PAGE_EXECUTE_READWRITE,&old));
    jump(base+r,fn);
    assert(VirtualProtect(base+r,14,old,&tmp)&&FlushInstructionCache(process,base+r,14));
}
template<class F> F redirected(u32 at){
    assert(base[at]==0xe8);
    return reinterpret_cast<F>(base+at+5+get<int>(base,at+1));
}
static std::atomic<int> allocations;
static unsigned factoryAllocations;
static ptr allocate(size_t n){++allocations;++factoryAllocations;return malloc(n);}
static void reclaim(ptr p){if(p)--allocations;free(p);}
struct Graphics {
    ID3D11Device* dev;
    ID3D11DeviceContext* dc;
    void open(){
        D3D_FEATURE_LEVEL level;
        require(D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_WARP,nullptr,0,nullptr,0,D3D11_SDK_VERSION,&dev,&level,&dc));
        assert(level>=D3D_FEATURE_LEVEL_11_0);
    }
    void close(){
        dc->ClearState();dc->Flush();dc->Release();assert(!dev->Release());
    }
};
static Graphics gfx;
static u8 manager[128]{},native[96]{},systemData[4096]{},world[64]{};
static void view(ID3D11DeviceContext* dc){
    set(native+8,dc);
    redirected<Stage>(beginCall)(manager,native,world);
}
static void clean(){
    view(nullptr);
    assert(allocations==0);
}
static Handle obtain(Create fn,unsigned stride,unsigned count,const void* data){
    Handle h{};
    using Init=void(*)(Handle*);
    Init(base+initRva)(&h);
    assert(h.empty());
    assert(fn(&h,base+rendererRva,stride,count,data));
    assert(h.payload&&h.control&&h.payload==h.alias&&h.type==base+inputType);
    return h;
}
static void release(Handle& h){Release(base+freeRva)(&h);}
static bool pooled(Handle& h){
    auto refs=get<LONG>(h.control,8);
    assert(refs==1||refs==2);
    return refs==2;
}
struct Result {
    ID3D11Buffer* readback;
    std::vector<u8> expected;
    void verify(){
        D3D11_MAPPED_SUBRESOURCE mapped{};
        require(gfx.dc->Map(readback,0,D3D11_MAP_READ,0,&mapped));
        assert(!memcmp(mapped.pData,expected.data(),expected.size()));
        gfx.dc->Unmap(readback,0);readback->Release();
    }
};
static std::vector<Result> records;
static void capture(ID3D11Buffer* in,const std::vector<u8>& reference){
    ID3D11Buffer* staging=nullptr;
    D3D11_BUFFER_DESC d{};
    d.ByteWidth=unsigned(reference.size());
    d.Usage=D3D11_USAGE_STAGING;d.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
    require(gfx.dev->CreateBuffer(&d,nullptr,&staging));
    gfx.dc->CopyResource(staging,in);
    records.push_back({staging,reference});
}
static void verifyAll(){
    for(auto &r:records)r.verify();
    records.clear();
}
static unsigned completed;
static bool sampling;
static void (*task)(Path);
template<Path path>
static void drawBody(void*,u8*,void*,void*){task(path);}
static void csBody(void*,u8*,void*){task(Kernel);}
static void invoke(Path kind,u8* context=native){
    if(kind==Kernel)redirected<Stage>(kernelCall)(nullptr,context,nullptr);
    else get<DrawFn>(base,families[kind].slot)(nullptr,context,nullptr,nullptr);
}
static Create getCreator(Path path,unsigned i){
    return redirected<Create>(path==Kernel?temporary:families[path].buffer[i]);
}
static Handle from(Path path,unsigned i,unsigned n,const std::vector<u8>& data){
    assert(data.size()==n*bytesPerItem[i]);
    return obtain(getCreator(path,i),bytesPerItem[i],n,data.data());
}
static void suite(Path path){
    for(unsigned slot=0;slot<4;slot++){
        if((slot==3)!=(path==Kernel))continue;
        for(unsigned n:{1u,2u,15u,16u,17u,32u,88u,19u,33u,17u,16384u}){
            std::vector<u8> data(n*bytesPerItem[slot],u8(8+path));
            for(unsigned j=0;j<4;++j){
                if(j==1)data.back()^=0x80;
                if(j==3)data[0]^=0x01;
                auto h=from(path,slot,n,data);
                if(!sampling)assert(pooled(h));
                capture(get<ID3D11Buffer*>(h.payload,0),data);
                ++completed;
                release(h);
            }
        }
    }
}
#include "render_shader.inc"
static bool fullGuards;
static bool installedSites(bool,bool);
#include "render_guard.inc"
#include "render_probe.inc"
#include "render_long.inc"
static void warp(){
    gfx.open();
    set(base+rendererRva+0x80,gfx.dev);
    patch(0x1756300,allocate);patch(0x17562d0,reclaim);patch(0x17556a8,&GetCurrentThreadId);
    set(base+rendererRva+0x2928,GetCurrentThreadId());
    set(base+rendererRva+0x28,DWORD(0));
    set(base+ant::systemPtr,systemData);
    set(systemData+0x68,world);
    set(systemData+0xce0,DWORD(5));
    caller(families[0].entry,(ptr)drawBody<Quad>);
    caller(families[1].entry,(ptr)drawBody<Ring>);
    caller(families[2].entry,(ptr)drawBody<Distortion>);
    caller(kernelFn,(ptr)csBody);
    view(gfx.dc);
    puts("WARP device created; calling native constructor and resource factory");
    std::vector<u8> test(64,0x5a);
    auto first=obtain(Create(base+makeRva),64,1,test.data());
    assert(inspect(first,gfx.dev,64,1));
    release(first);
    assert(!allocations);
    puts("PASS native EDF buffer factory, ownership layout, real SRV and destruction");
    task=suite;
    for(auto p:{Quad,Ring,Distortion,Kernel})invoke(p);
    clean();
    verifyAll();
    printf("PASS WARP: %u queued byte comparisons after reuse and eviction; 9 EFS sites and compute\n",completed);
    shaders();
    if(fullGuards||checkFour||extended)longLifetime(extended?32:checkFour?4:16);
    if(fullGuards)lifecycle();
    if(sampling)compareLoad();
    if(probing)probeLoad();
    gfx.close();
}
static bool installedSites(bool drawOn,bool kernelOn){
    for(auto& f:families){
        if((get<ptr>(base,f.slot)!=base+f.entry)!=drawOn)return false;
        for(auto s:f.buffer)if((redirected<ptr>(s)!=base+makeRva)!=drawOn)return false;
    }
    return (redirected<ptr>(beginCall)!=base+beginFn)==(drawOn||kernelOn)
        && (redirected<ptr>(kernelCall)!=base+kernelFn)==kernelOn
        && (redirected<ptr>(temporary)!=base+makeRva)==kernelOn
        && redirected<ptr>(0x16af67)==base+makeRva && redirected<ptr>(0x16b340)==base+freeRva;
}
}
int wmain(int argc,wchar_t** argv){
    using namespace checkfx;
    setvbuf(stdout,nullptr,_IONBF,0);
    assert(argc==3);
    process=GetCurrentProcess();
    auto pe=LoadLibraryExW(argv[1],nullptr,DONT_RESOLVE_DLL_REFERENCES);
    assert(pe && loadImage((u8*)pe));
    assert(commonOK()&&drawOK()&&computeOK()&&installedSites(false,false));
    auto is=[&](LPCWSTR name){return !wcscmp(name,argv[2]);};
    if(is(L"rollback")){injection();return 0;}
    auto disable=[](LPCWSTR name){
        assert(WritePrivateProfileStringW(L"CrowdPose",name,L"0",L".\\build\\smoke.ini"));
    };
    bool drawing=true,computing=true;
    if(is(L"old")){disable(L"EfsBufferPool");disable(L"ComputeInputPool");drawing=computing=false;}
    if(is(L"draw-off")){disable(L"EfsBufferPool");drawing=false;}
    if(is(L"cs-off")){disable(L"ComputeInputPool");computing=false;}
    if(is(L"no-cache"))disable(L"ComputeInputCache");
    checkFour=is(L"four")||is(L"legacy")||is(L"unsupported");
    fallbackProbe=is(L"probe4");extended=is(L"probe32");
    if(checkFour||fallbackProbe||extended){
        const auto value=is(L"legacy")?nullptr:extended?L"32":is(L"unsupported")?L"17":L"4";
        assert(WritePrivateProfileStringW(L"CrowdPose",L"ComputeLongSlots",value,L".\\build\\smoke.ini"));
    }
    if(is(L"external")){
        assert(LoadLibraryW(L"build\\ref\\EfsBufferPool.dll"));
        drawing=computing=false;
    }
    if(is(L"adjacent"))drawing=computing=false;
    if(is(L"foreign-view")){patch(beginCall-1,u8(base[beginCall-1]^1));drawing=computing=false;}
    if(is(L"foreign-draw")){patch(families[2].entry+2,u8(base[families[2].entry+2]^1));drawing=false;}
    if(is(L"foreign-cs")){patch(kernelFn,u8(base[kernelFn]^1));computing=false;}
    HMODULE mod=LoadLibraryW(L"build\\smoke.dll");
    assert(mod);
    auto address=GetProcAddress(mod,"EML6_Load");
    decltype(&EML6_Load) load;
    memcpy(&load,&address,sizeof load);
    PluginInfo ver{};
    assert(load&&load(&ver)&&ver.pluginVersion==0x900090000ULL);
    assert(load(&ver)&&installedSites(drawing,computing));
    assert(!verify()&&!crowd::poolOK()&&!impact::valid()&&!ant::valid()&&redirected<ptr>(gather::site)!=base+0x11a70b0&&!targets::valid());
    printf("PASS %ls: EFS=%d compute=%d, existing CrowdPose hooks remain installed\n",argv[2],drawing,computing);
    fullGuards=is(L"warp");sampling=is(L"test");cacheExpected=!is(L"no-cache");
    probing=is(L"probe")||fallbackProbe||extended;
    long offset=sampling?logSize():0;
    if(fullGuards||sampling||!cacheExpected||probing||checkFour)warp();
    if(sampling){
        auto x=readSince(offset);
        assert(x.find("FXDISPATCH path=compute")!=x.npos&&x.find("FXPROBE ")==x.npos);
    }
    return 0;
}
