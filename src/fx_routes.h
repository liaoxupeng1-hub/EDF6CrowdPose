#pragma once
#include "fx_pool.h"
namespace fx {
constexpr u32 beginCall=0x11e223d, beginFn=0x11b6340;
constexpr u32 kernelCall=0x16c9b1, kernelFn=0x16ae40, temporary=0x16af29;
struct DrawRoute {u32 slot,entry,size,digest,buffer[3];};
constexpr DrawRoute families[]={
    {0x1a09dc0,0x10dd1f0,1768,0xc4e928c0,{0x10dd422,0x10dd447,0x10dd4bb}},
    {0x19dc0b0,0x10dc020,1768,0x3f029325,{0x10dc252,0x10dc277,0x10dc2eb}},
    {0x1a39da0,0x10de520,1941,0x948634a0,{0x10dea1e,0x10dea41,0x10deaa2}}
};
constexpr Check common[]={
    {0x11e222b,28,0x1e789aa6},{beginFn,93,0xf7ba7da3},
    {initRva,33,0x6d0b5e17},{0x11600f0,41,0xae88f3bb},{0x113f160,28,0xe0e34084},
    {makeRva,350,0xbcbf5a25},{0x113f4b0,48,0x3299f49e},{0x113f520,435,0x7a2a6823},
    {0x15e630,80,0x7f4e460e},{freeRva,15,0x1639771d},{0x1160120,15,0x390356d0},
    {0x113f1a0,122,0x0ce886a3},{0x113ee60,633,0x7085c48f},{0x11169a0,106,0xc53c8715}
};
static bool slotValid(u32 slot,u32 entry){
    auto expected=base+entry;
    return match(slot,reinterpret_cast<const u8*>(&expected),sizeof expected);
}
static bool commonOK(){
    for(auto s:common)if(!crowd::sig(s.r,s.n,s.h))return false;
    return slotValid(ownerType,0x11169a0)&&slotValid(ownerType+8,0x1116980)
        && slotValid(ownerType+16,0x11167f0)&&slotValid(inputType,0x1160130);
}
static bool drawOK(){
    for(auto& f:families)
        if(!slotValid(f.slot,f.entry)||!crowd::sig(f.entry,f.size,f.digest))return false;
    return true;
}
static bool computeOK(){
    return crowd::sig(0x16c9a7,23,0x83200213)&&crowd::sig(kernelFn,1321,0x86130d0c);
}
static bool external(bool checkFolder){
    constexpr wchar_t name[]=L"EfsBufferPool.dll";
    if(GetModuleHandleW(name))return true;
    if(!checkFolder)return false;
    // Also yield before the other DLL's turn in a directory enumeration.
    auto part=wcsrchr(iniPath,L'\\');
    if(!part)return false;
    size_t length=part+1-iniPath;
    wchar_t adjacent[1100];
    if(length+sizeof(name)/sizeof(*name)>1100)return true;
    memcpy(adjacent,iniPath,length*sizeof(wchar_t));
    memcpy(adjacent+length,name,sizeof(name));
    auto flags=GetFileAttributesW(adjacent);
    return flags!=INVALID_FILE_ATTRIBUTES && !(flags&FILE_ATTRIBUTE_DIRECTORY);
}

// A world call qualifies a thread and immediate context, but no lock is
// ever held between calls. A second view invalidates older thread tickets.
// Concurrent or recursive activity always continues in EDF.
static std::atomic_flag occupied=ATOMIC_FLAG_INIT;
static u64 generation;
struct DispatchSample {
    int choice;
    unsigned inputs,length;
    u64 inputTicks;
};
struct Thread {
    u64 ticket;
    unsigned nesting;
    Path path;
    bool servicing;
    DispatchSample* interval;
};
static thread_local Thread local{0,0,None,false,nullptr};
static bool disabled;
static unsigned poll;
static ID3D11DeviceContext* unpack(u8* native){
    return native?get<ID3D11DeviceContext*>(native,8):nullptr;
}
static void start(u8* native){
    local.ticket=0;
    if(local.nesting||occupied.test_and_set(std::memory_order_acquire))return;
    struct Exit { ~Exit(){occupied.clear(std::memory_order_release);} } exit;
    ++generation;
    if(quad97::enabled)quad97::cache.clear();
    if(disabled)return;
    if(!poll){
        if(external(false)){
            disabled=true;
            store.invalidate();
            logline("FX OFF external EfsBufferPool loaded");
            return;
        }
        poll=120;
    }
    --poll;

    auto dc=unpack(native);
    auto sys=get<u8*>(base,ant::systemPtr);
    ptr world=nullptr;
    u32 step=0;
    // The rendering thread need not own the game system. Observe only
    // scalar identity and the simulation clock, never traverse a world.
    if(!dc || dc->GetType()!=D3D11_DEVICE_CONTEXT_IMMEDIATE || !sys ||
       !read(sys+0x68,&world,sizeof world) || !world ||
       !read(sys+0xce0,&step,sizeof step) || sys!=get<u8*>(base,ant::systemPtr)){
        if(store.context)store.invalidate();
        return;
    }
    ID3D11Device* device=nullptr;
    dc->GetDevice(&device);
    if(!device){store.invalidate();return;}
    device->Release();
    if(device!=get<ID3D11Device*>(base,rendererRva+0x80)){store.invalidate();return;}
    if(store.context!=dc || store.device!=device || store.system!=sys ||
       store.world!=world || step<store.lastStep){
        store.invalidate();
        store.context=dc;store.device=device;store.world=world;store.system=sys;
    }
    if(store.clock && ++store.idle>=180){store.empty();store.idle=0;}
    store.lastStep=step;
    local.ticket=generation;
    if(logging){
        static bool entered=false;
        if(!entered){entered=true;logline("USED FxView immediate");}
        if(metrics.views>=600)metrics.flush();
        ++metrics.views;
        if(quad97::sampling)quad97::sample.begin();
    }
}
using Stage=void(*)(void*,u8*,void*);
static void worldBegin(void* manager,u8* native,void* view){
    local.ticket=0;
    Stage(base+beginFn)(manager,native,view);
    start(native);
}
struct Pass {
    bool lease=false;
    Path saved;
    Pass(Path wanted,u8* native):saved(local.path){
        if(quad97::enabled&&saved==Quad)quad97::cache.clear();
        if(saved==Quad&&quad97::sample.on)quad97::sample.clear();
        local.path=None;
        if(local.nesting++ || !local.ticket || occupied.test_and_set(std::memory_order_acquire))return;
        lease=true;
        if(local.ticket==generation && store.context && store.context==unpack(native) &&
           store.device==get<ID3D11Device*>(base,rendererRva+0x80))local.path=wanted;
        if(quad97::enabled&&local.path!=Quad)quad97::cache.clear();
        if(quad97::sample.on&&local.path!=Quad)quad97::sample.clear();
    }
    ~Pass(){
        if(quad97::enabled&&local.path==Quad)quad97::cache.next();
        local.path=saved;
        --local.nesting;
        if(lease)occupied.clear(std::memory_order_release);
    }
};
using DrawFn=void(*)(void*,u8*,void*,void*);
template<Path path> static void draw(void* object,u8* ctx,void* transform,void* params){
    Pass active(path,ctx);
    DrawFn(base+families[path].entry)(object,ctx,transform,params);
}
static void dispatch(void* object,u8* ctx,void* arg){
    Pass active(Kernel,ctx);
    auto run=Stage(base+kernelFn);
    if(local.path!=Kernel||(!compareOn&&(!probeOn||!probe.pick())))return run(object,ctx,arg);
    // Assign the treatment once at entry, before any input work. Measure
    // the entire stock dispatch on the same request as the input timer.
    // Arm 2 observes the normal pool path only. It never forces a miss.
    DispatchSample sample{compareOn?metrics.pick():2,0,0,0};
    local.interval=&sample;
    struct Clear {~Clear(){local.interval=nullptr;}} clear;
    if(sample.choice<0)return run(object,ctx,arg);
    const bool seen=metrics.used[Kernel],same=metrics.compared;
    auto& rec=metrics.data[Kernel];
    const u64 calls=rec.requests,created=rec.created,updated=rec.updates,matched=rec.matched;
    const u64 priorPromotions=probe.promoted;
    LARGE_INTEGER first,last;
    QueryPerformanceCounter(&first);
    run(object,ctx,arg);
    QueryPerformanceCounter(&last);
    // Only compare one eligible transient. Exclude first-use log writes.
    if(sample.inputs==1&&seen==metrics.used[Kernel]&&same==metrics.compared){
        if(sample.choice==2){
            if(rec.requests!=calls+1)return;
            unsigned kind=rec.created!=created?0:rec.updates!=updated?1:rec.matched!=matched?2:3;
            if(kind<3){
                if(kind==1&&priorPromotions!=probe.promoted)kind=3;
                probe.record(sample.length,kind,sample.inputTicks,last.QuadPart-first.QuadPart);
            }
            return;
        }
        auto &r=rec.complete[sample.length>small][sample.choice];
        ++r.count;r.bytes+=sample.length*32;r.ticks+=last.QuadPart-first.QuadPart;
    }
}
// The private TLS path identifies only the exact native entry, and each
// intercepted call also fixes the expected array stride at compile time.
template<Path path,unsigned index>
static bool request(Handle* out,u8* renderer,unsigned stride,unsigned n,const void* input){
    auto native=Create(base+makeRva);
    if(local.path!=path||local.servicing||local.nesting!=1)
        return native(out,renderer,stride,n,input);
    local.servicing=true;
    struct Guard {~Guard(){local.servicing=false;}} guard;
    auto& rec=metrics.data[path];
    if(logging)++rec.requests;
    if(!n || n>maximum || !input || !out || !out->empty() || renderer!=base+rendererRva ||
       get<ID3D11Device*>(renderer,0x80)!=store.device || stride!=bytesPerItem[index]){
        if(logging)++rec.rejected;
        return native(out,renderer,stride,n,input);
    }
    store.idle=0;
    int measure=-1;
    if(compareOn){
        if(path==Kernel && local.interval && ++local.interval->inputs==1){
            local.interval->length=n;
            measure=local.interval->choice;
        }else measure=metrics.pick();
    }else if(path==Kernel&&local.interval&&++local.interval->inputs==1){
        local.interval->length=n;
        measure=2;
    }
    LARGE_INTEGER first{},last{};
    if(measure>=0)QueryPerformanceCounter(&first);
    bool ok=measure==0?native(out,renderer,stride,n,input):
                       store.acquire(*out,index,n,input,path,rec);
    if(measure>=0){
        QueryPerformanceCounter(&last);
        if(measure==2)local.interval->inputTicks=last.QuadPart-first.QuadPart;
        else{
            auto& sample=rec.timings[n>small][measure];
            sample.count++;sample.bytes+=stride*n;sample.ticks+=last.QuadPart-first.QuadPart;
            if(!measure)++rec.reference;
        }
    }
    if(logging && (rec.updates||rec.matched))metrics.note(path,rec.matched!=0);
    return ok;
}

#include "quad_bind097.h"
template<Path path> static void add(Edit* dst,int& count){
    const auto& f=families[path];
    dst[count++]={f.slot,8,(ptr)draw<path>,f.entry};
    dst[count++]={f.buffer[0],5,(ptr)request<path,0>};
    dst[count++]={f.buffer[1],5,(ptr)request<path,1>};
    dst[count++]={f.buffer[2],5,(ptr)request<path,2>};
}
static bool installPools(bool drawing,bool compute,bool cache,bool compare){
    if(!drawing&&!compute)return false;
    if(external(true)){logline("REFUSED FX: external EfsBufferPool");return false;}
    if(!commonOK()){logline("REFUSED FX: ownership or view signature");return false;}
    if(drawing&&!drawOK()){logline("REFUSED EfsBufferPool: native draw conflict");drawing=false;}
    if(compute&&!computeOK()){logline("REFUSED ComputeInputPool: compute conflict");compute=false;}
    if(!drawing&&!compute)return false;
    contentOn=compute&&cache;
    compareOn=logging&&compare;
    probeOn=probeOn&&logging&&compute&&!compareOn;
    Edit plan[15]{};
    int count=0;
    // Install the render ticket last. Until then all requests are native.
    if(drawing){add<Quad>(plan,count);add<Ring>(plan,count);add<Distortion>(plan,count);}
    if(compute){
        plan[count++]={temporary,5,(ptr)request<Kernel,3>};
        plan[count++]={kernelCall,5,(ptr)dispatch};
    }
    plan[count++]={beginCall,5,(ptr)worldBegin};
    auto valid=[&]{return !external(false)&&commonOK()&&(!drawing||drawOK())&&(!compute||computeOK());};
    if(!valid() || !commitEdits(plan,count,valid)){
        logline("REFUSED FX installation");return false;
    }
    if(drawing)logline("ACTIVE EfsBufferPool paths=3 sites=9");
    if(drawing&&quad97::wanted&&!compareOn)
        logline(quad97::install()?"ACTIVE EfsQuadExact readOnly rows=1":"REFUSED EfsQuadExact owner or signature");
    quad97::sampling=quad97::sampling&&drawing&&!compareOn&&!quad97::enabled;
    if(quad97::sampling)logline("ACTIVE QuadSample views=1/8 observation only");
    if(compute)logline("ACTIVE ComputeInputPool stride=32 slots=",longSlots,true);
    if(contentOn)logline("ACTIVE ComputeInputCache variants=16");
    if(compareOn)logline("ACTIVE FxCompare cpu=sampled");
    if(probeOn)logline("ACTIVE ComputeProbe stride=32 sample=1/128");
    return true;
}
}
