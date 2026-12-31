#pragma once
#include "physics099.h"
// One current explosion candidate only. Preserve the stock handle lookup,
// raw body row and owner at the boundary BEFORE the independent self/team
// filter. Nothing from this lookup is reused for the next ID or callback.
namespace area97 {
constexpr u32 at=0x542ce7,back=0x542d1c,bytes=back-at;
static bool enabled=false;
struct Counts {u64 direct,absent,native,owners;};
static thread_local Counts seen{};
static bool valid(){
    return parts97::ownSearch()&&swarm::collector(nullptr)&&crowd::sig(at,bytes,0x3c1868dc)
        &&crowd::sig(0x542da0,1343,0xd254bd73)&&crowd::sig(0x11ad2e0,96,0x8283f767)
        &&crowd::sig(0x108200,89,0x826678c0)&&ant::batch::valid()
        &&get<ptr>(base,bullet::readerVT+0x80)==base+0xdab170&&crowd::sig(0xdab170,19,0x25d72738);
}
using Raw=u8*(*)(u8*,u32);
static inline __m128i result(u8* handle,u8* owner){
    if(logging)seen.owners+=owner!=nullptr;
    return _mm_set_epi64x(intptr_t(owner),intptr_t(handle));
}
// Other readers may have effects. Call exactly the original three methods
// with the current world (including changes by an earlier callback).
static __attribute__((noinline)) __m128i stock(u8* sys,u32 id,u8** dst){
    if(logging)++seen.native;
    auto handle=ant::Body(base+0x11ad2e0)(sys,id);
    if(!handle)return _mm_setzero_si128();
    auto reader=get<u8*>(sys,0x58)+32;
    auto fn=get<Raw>(get<u8*>(reader,0),0x80);
    *dst=fn(reader,id);
    return result(handle,ant::Owner(base+0x108200)(handle));
}
static __m128i lookup(u8* sys,u32 id,u8** dst){
    auto world=get<u8*>(sys,0x58);
    if(!world||get<ptr>(world,32)!=base+bullet::readerVT||
       get<ptr>(base,bullet::readerVT+0x68)!=base+0xdac200||
       get<ptr>(base,bullet::readerVT+0x80)!=base+0xdab170||
       get<ptr>(base,bullet::readerVT+0xe8)!=base+0xdab360)return stock(sys,id,dst);
    auto reader=world+32;
    const auto index=id&0xffffffu;
    const auto items=get<u8*>(reader,24);
    if(index==0xffffffu||!items||index>=get<u32>(reader,32))return stock(sys,id,dst);
    const auto row=items+size_t(index)*176;
    if(!(row[84]&3)||get<u32>(row,80)!=id)return stock(sys,id,dst);
    const auto map=get<u8*>(reader,0xb8);
    const auto mask=get<u32>(reader,0xc4);
    if(!map||!mask||mask>65535||(mask&(mask+1u)))return stock(sys,id,dst);
    // Same hash and current presence bit as the native reader. A long
    // probe uses DAB360. An absent handle must leave [RSP+68] untouched.
    auto h=area99::property<0x8001,2>(reader,id,index,map,mask);
    auto handle=h?get<u8*>(reinterpret_cast<u8*>(h),0):nullptr;
    if(!handle){
        if(logging)++seen.absent;
        return _mm_setzero_si128();
    }
    *dst=row;
    if(get<u8*>(handle,0x100)!=sys||get<u32>(handle,0xf0)!=id){
        if(logging)++seen.native;
        return result(handle,ant::Owner(base+0x108200)(handle));
    }
    auto o=area99::property<0,2>(reader,id,index,map,mask);
    if(logging)++seen.direct;
    return result(handle,o?get<u8*>(reinterpret_cast<u8*>(o),0):nullptr);
}
static bool install(){
    if(!valid())return false;
    Edit change{at,bytes,(ptr)lookup};
    return enabled=commitEdits(&change,1,valid);
}
static void report(ProbeLog& log,u64 up){
    if(logging)area99::report(log,up);
    if(!enabled||!logging||!(seen.direct|seen.absent|seen.native))return;
    char s[236];
    snprintf(s,sizeof s,"AREA_IDS tid=%lu up=%llu direct=%llu absent=%llu native=%llu owners=%llu",
        GetCurrentThreadId(),up,seen.direct,seen.absent,seen.native,seen.owners);
    log.line(s);seen={};
}
}
