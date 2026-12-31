#pragma once
#include <d3d11.h>

// Private input resources for the stock EDF renderer. All state below is
// touched under a nonblocking render lease. Never own a game pointer in a
// static destructor (the renderer may already be gone at DLL detach).
namespace fx {
constexpr u32 rendererRva=0x2136ff0, initRva=0x1116740, makeRva=0x1116820,
              freeRva=0x11167e0, inputType=0x17695e0, ownerType=0x1a3b6f0;
constexpr unsigned small=16, variants=16, maximum=16384;
enum Path:unsigned { Quad, Ring, Distortion, Kernel, None };
constexpr unsigned bytesPerItem[]={64,48,16,32};
struct Handle {
    ptr type;
    u8 *payload,*control,*renderer,*alias;
    bool empty() const {
        return type==base+inputType && !payload && !control && !renderer && !alias;
    }
    void shareWith(Handle& out) const {
        InterlockedIncrement(reinterpret_cast<volatile LONG*>(control+8));
        out=*this;
    }
};
static_assert(sizeof(Handle)==40 && offsetof(Handle,control)==16);
using Create=bool(*)(Handle*,u8*,unsigned,unsigned,const void*);
using Release=void(*)(Handle*);

struct Slot {
    Handle held;
    ID3D11Buffer* gpu; // borrowed through held
    unsigned length;
    u64 used;
    void drop(){
        if(gpu)Release(base+freeRva)(&held);
        *this={};
    }
};
struct Row {
    Slot frequent[small],other[4];
    Slot& select(unsigned length){
        if(length<=small)return frequent[length-1];
        Slot* candidate=&other[0];
        for(auto &item:other){
            if(item.length==length)return item;
            if(item.used<candidate->used)candidate=&item;
        }
        return *candidate;
    }
};
// The first copy is in the normal 32-byte row. The following fifteen
// slots are only accessed when comparing small compute inputs.
struct Dictionary {
    Slot extra[variants-1];
    unsigned next;
    u8 snapshot[variants][small*32];
    Slot& at(Slot& first,unsigned i){return i?extra[i-1]:first;}
};
static_assert(variants==16 && small==16);
#include "quad097.h"
static bool contentOn=false,compareOn=false;
#include "fx_long.h"
#include "fx_probe.h"
static const char* const label[]={"quad","ring","distortion","compute"};
struct Arm { u64 count,bytes,ticks; };
struct Record {
    u64 requests,created,updates,matched,rejected,reference,uploaded;
    Arm complete[2][2];
    Arm timings[2][2]; // small/large, native/pooled
};
struct Meters {
    Record data[4];
    unsigned views;
    bool used[4],compared;
    u32 random;
    void note(Path kind,bool equal){
        if(!used[kind]){
            used[kind]=true;
            char s[96];
            std::snprintf(s,sizeof s,"USED %s path=%s",kind==Kernel?"ComputeInputPool":"EfsBufferPool",label[kind]);
            logline(s);
        }
        if(kind==Kernel&&equal&&!compared){compared=true;logline("USED ComputeInputCache exact");}
    }
    // Sparse measurements use a private random sequence. A request runs
    // once. The two arms see different inputs, never replay or double draw.
    int pick(){
        if(!compareOn)return -1;
        if(!random)random=0x86d32b9d;
        random^=random<<13;random^=random>>17;random^=random<<5;
        return (random&31u)?-1:int((random>>5)&1);
    }
    void flush(){
        if(!logging||!views)return;
        char s[210];
        LARGE_INTEGER hz{};
        if(compareOn)QueryPerformanceFrequency(&hz);
        for(unsigned k=0;k<4;k++){
            auto &r=data[k];
            if(!r.requests)continue;
            std::snprintf(s,sizeof s,"FXCOUNT path=%s views=%u calls=%llu new=%llu upload=%llu same=%llu pass=%llu ref=%llu bytes=%llu",
                label[k],views,r.requests,r.created,r.updates,r.matched,r.rejected,r.reference,r.uploaded);
            logline(s);
            if(k==Kernel&&probeOn)probe.flush(views);
            for(int i=0;i<(k==Kernel?4:2);i++){
                int band=i&1;
                auto* values=i<2?r.timings[band]:r.complete[band];
                auto& a=values[0];
                auto& b=values[1];
                if((!a.count&&!b.count)||!hz.QuadPart)continue;
                const double ns=1e9/double(hz.QuadPart);
                std::snprintf(s,sizeof s,"%s path=%s small=%d native=%llu,%llu,%.0f pool=%llu,%llu,%.0f",
                    i<2?"FXTIME":"FXDISPATCH",label[k],!band,a.count,a.bytes,a.ticks*ns,b.count,b.bytes,b.ticks*ns);
                logline(s);
            }
            r={};
        }
        if(quad97::enabled)quad97::cache.flush(views);
        if(quad97::sampling)quad97::sample.show(views);
        views=0;
    }
};
static Meters metrics{};

// Any discrepancy in ownership or layout leaves the native result intact.
// No additional native call on failure. Validate on creation only.
static ID3D11Buffer* inspect(const Handle& h,ID3D11Device* device,unsigned stride,unsigned n){
    if(h.type!=base+inputType || !h.payload || h.alias!=h.payload || !h.control ||
       h.renderer!=base+rendererRva || get<ptr>(h.control,0)!=base+ownerType ||
       get<u8*>(h.control,16)!=h.payload || get<u32>(h.payload,24)!=n*stride)return nullptr;
    auto gpu=get<ID3D11Buffer*>(h.payload,0);
    auto srv=get<ID3D11ShaderResourceView*>(h.payload,8);
    if(!gpu||!srv)return nullptr;
    D3D11_BUFFER_DESC bd{};
    gpu->GetDesc(&bd);
    if(bd.ByteWidth!=n*stride||bd.StructureByteStride!=stride||bd.Usage!=D3D11_USAGE_DEFAULT||
       bd.CPUAccessFlags||bd.MiscFlags!=D3D11_RESOURCE_MISC_BUFFER_STRUCTURED||
       bd.BindFlags!=(D3D11_BIND_SHADER_RESOURCE|D3D11_BIND_UNORDERED_ACCESS))return nullptr;
    ID3D11Device* parent=nullptr;
    gpu->GetDevice(&parent);
    if(!parent)return nullptr;
    parent->Release();
    if(parent!=device)return nullptr;
    D3D11_SHADER_RESOURCE_VIEW_DESC sd{};
    srv->GetDesc(&sd);
    if(sd.Format!=DXGI_FORMAT_UNKNOWN ||
       (sd.ViewDimension!=D3D11_SRV_DIMENSION_BUFFER && sd.ViewDimension!=D3D11_SRV_DIMENSION_BUFFEREX) ||
       sd.Buffer.FirstElement!=0 || sd.Buffer.NumElements!=n)return nullptr;
    ID3D11Resource* source=nullptr;
    srv->GetResource(&source);
    if(!source)return nullptr;
    source->Release();
    return source==gpu?gpu:nullptr;
}

struct Store {
    Row byStride[4];
    Dictionary keys[small];
    ID3D11DeviceContext* context;
    ID3D11Device* device;
    ptr system,world;
    u32 lastStep;
    u64 clock;
    unsigned idle;
    LongTail tail;
    void empty(){
        if(quad97::enabled)quad97::cache.change();
        if(quad97::sampling)quad97::sample.clear();
        if(probeOn)probe.cleared();
        tail.clear();
        for(auto& row:byStride){
            for(auto& x:row.frequent)x.drop();
            for(auto& x:row.other)x.drop();
        }
        for(auto& dict:keys){
            for(auto& x:dict.extra)x.drop();
            dict.next=0; // stale bytes are never compared without a live slot
        }
        clock=0;
    }
    void invalidate(){
        if(clock)empty();
        context=nullptr;device=nullptr;system=nullptr;world=nullptr;lastStep=0;idle=0;
        metrics.flush();
    }
    bool acquire(Handle& dst,unsigned index,unsigned n,const void* data,Path path,Record& stat){
        unsigned stride=bytesPerItem[index];
        unsigned bytes=n*stride;
        Slot* item=&byStride[index].select(n);
        if(path==Quad&&n==1&&index<3&&quad97::sample.on)quad97::sample.see(index,data);
        if(path==Quad&&n==1&&index<3&&quad97::enabled){
            if(quad97::cache.tryGet(index,*item,data,dst)){
                item->used=++clock;
                if(logging)++stat.matched;
                return true;
            }
        }
        Dictionary* dict=nullptr;
        if(path==Kernel && contentOn && n<=small){
            dict=&keys[n-1];
            for(unsigned i=0;i<variants;i++){
                Slot& test=dict->at(*item,i);
                if(!test.gpu)break;
                if(!memcmp(dict->snapshot[i],data,bytes)){
                    test.held.shareWith(dst);
                    if(logging)++stat.matched;
                    return true;
                }
            }
            item=&dict->at(*item,dict->next);
        }
        const bool large=path==Kernel && n>small;
        if(large && longSlots>4 && item->length!=n){
            unsigned old=item->length;
            if(tail.promote(*item,n) && probeOn){
                // A tail hit would have missed in the unchanged four-slot row.
                probe.shadow.add(n,old);
                ++probe.promoted;
            }
        }
        if(item->length!=n){
            auto ok=Create(base+makeRva)(&dst,base+rendererRva,stride,n,data);
            ID3D11Buffer* gpu=ok?inspect(dst,device,stride,n):nullptr;
            if(!gpu){
                if(logging)++stat.rejected;
                return ok;
            }
            if(large&&probeOn){
                probe.shadow.add(n,item->length);
                ++probe.creations;
            }
            if(large&&longSlots>4)tail.replace(*item,n);
            else item->drop();
            dst.shareWith(item->held);
            item->gpu=gpu;
            item->length=n;
            if(logging)++stat.created;
        }else{
            // Same byte length, same immediate context, same order as
            // native submission. D3D11 owns the copy after this returns.
            context->UpdateSubresource(item->gpu,0,nullptr,data,0,0);
            item->held.shareWith(dst);
            if(logging){++stat.updates;stat.uploaded+=bytes;}
            if(path==Kernel&&probeOn&&n>small)++probe.updates;
        }
        item->used=++clock;
        if(dict){
            memcpy(dict->snapshot[dict->next],data,bytes);
            dict->next=(dict->next+1)%variants;
        }
        return true;
    }
};
static Store store{};
}
