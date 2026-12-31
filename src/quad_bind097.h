#pragma once
namespace quad97 {
constexpr u32 bindSite[]={0x10dd45e,0x10dd471,0x10dd4cd};
using Assign=u64(*)(u8*,u64,u64,Handle*);
static bool valid(){
    return crowd::sig(0x10dd44c,0x49,0x6fd943ad)&&crowd::sig(0x10dd4c0,0x1e,0x3f12452f)
        &&crowd::sig(0x15e5e0,0xf0,0x0ecaa18c)&&crowd::sig(0x1151330,125,0x30d1530e)
        &&slotValid(0x1a3c868,0x1144d80)&&crowd::sig(0x1144d80,0x120,0xd2e7f63a)
        &&crowd::sig(0x111f3e0,0x18c,0x5c67df68)&&crowd::sig(0x1160130,9,0x7fb591de)
        &&crowd::sig(0x113ee60,633,0x7085c48f)&&crowd::sig(0x113f4b0,48,0x3299f49e);
}
// Only the same descriptor the native assignment is about to use. The
// engine's buffer action interprets 0 as SRV and 1 as unordered output.
// Cache validity is revoked for unexpected/writable descriptors even if
// their next input compares equal. Do not inspect the table after callbacks.
template<unsigned I>static u64 bind(u8* link,u64 index,u64 sub,Handle* incoming){
    constexpr auto bit=1u<<I;
    const auto native=Assign(base+0x15e5e0);
    if(!enabled||local.path!=Quad||local.nesting!=1||local.servicing||
       !(cache.pending&bit))return native(link,index,sub,incoming);
    auto& item=store.byStride[I].frequent[0];
    bool ok=false,retained=false;
    if(link&&index<65536&&!sub&&item.length==1&&item.gpu&&incoming&&
       item.held.payload==incoming->alias&&item.held.control==incoming->control){
        // 15E5E0 unconditionally follows the same three links to slot+16.
        auto state=get<u8*>(link,0);
        auto a=get<u8*>(state,0xf8);
        auto slot=get<u8*>(a,unsigned(index*8));
        auto addr=uintptr_t(slot);
        ok=addr>=65536&&((addr^(addr+23))<4096)&&!get<u32>(slot,0);
        if(ok){
            // Only an exact self-assignment of a pool-owned input. The
            // native render-thread release cannot destroy it, emit a queue
            // command or reach a destructor. Other threads always pass.
            auto dst=get<u8*>(slot,16);
            const DWORD tid=GetCurrentThreadId();
            retained=dst&&tid==get<DWORD>(base,rendererRva+0x2928)&&tid!=get<DWORD>(base,rendererRva+0x28)
                &&!memcmp(dst,incoming,sizeof(Handle))&&!memcmp(incoming,&item.held,sizeof(Handle))
                &&__atomic_load_n(reinterpret_cast<const LONG*>(incoming->control+8),__ATOMIC_ACQUIRE)>=3;
        }
    }
    const auto r=retained?u64(0):native(link,index,sub,incoming);
    if(cache.pending&bit){
        cache.pending&=~bit;
        if(ok){
            if(cache.fresh&bit)cache.available|=bit;
            cache.seen|=bit;
            if(logging&&retained)++cache.totals[I].retained;
            if(logging&&(cache.fresh&bit))++cache.totals[I].confirmed;
        }else{
            cache.blocked|=bit;
            if(logging)++cache.totals[I].unsafe;
        }
    }
    return r;
}
static bool install(){
    if(!valid())return false;
    Edit group[]={{bindSite[0],5,(ptr)bind<0>},{bindSite[1],5,(ptr)bind<1>},{bindSite[2],5,(ptr)bind<2>}};
    return enabled=commitEdits(group,3,valid);
}
}
