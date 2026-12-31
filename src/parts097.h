#pragma once
// Fresh target on the native locked blast queue. The old append constructed
// a temporary, reserved four parts, resized to EXACT count, copied to a new
// vector of the same size, then freed the first one. Its allocator is the
// game's in both cases. Never store a borrowed or plug-in buffer in a row.
namespace parts97 {
using Reserve=u8(*)(u8*,u64);
using Construct=u8*(*)(u8*,u8*);
constexpr u32 first=0x542189,last=0x5422ed,allocate=0x124190,build=0x114210;
static bool active=false;
static bool ownSearch(){
    u8 current[23],code[23],jumpCode[14];
    if(!imageRange(impact::gate,23)||!read(base+impact::gate,current,sizeof current))return false;
    auto p=reinterpret_cast<u8*>(uintptr_t(base)+impact::gate+14+get<int32_t>(current,10));
    jump(jumpCode,(ptr)impact::first);
    return impact::encode(code,p)&&!memcmp(current,code,sizeof code)&&equal(p,jumpCode,sizeof jumpCode);
}
static bool valid(){
    return ownSearch()&&crowd::sig(0x541ff0,0x38,0x38337dfb)&&crowd::sig(0x54203f,0x443,0x44ff44e5)
        &&crowd::sig(0x541f60,0x87,0x579294c7)&&crowd::sig(allocate,0x120,0x88f91976)
        &&crowd::sig(build,0x127,0x2abd7983)&&crowd::sig(0x11e9d0,0x70,0xd24b20b1)
        &&crowd::sig(0x543f00,0x20e,0xdc056b43);
}
#include "battle098.h"
struct Count {u64 moved,empty,other,parts,four,source;};
static thread_local Count observed{};
// The caller ignores this result. A zero-length input needs no reserve.
// 541F60 still calls the original allocator for the actual count.
static u8 reserve(u8* list,u64 n){
    if(n==4&&!get<ptr>(list,8)&&!get<u64>(list,16)&&!get<u64>(list,24))return 1;
    return Reserve(base+allocate)(list,n);
}
struct Parts{u8* data;u64 cap,n;};
static_assert(sizeof(Parts)==24);
static u8* append(u8* dst,u8* src){
    const auto x=get<Parts>(src,0x78);
    const auto ctor=Construct(base+build);
    if(!x.n||!x.data||x.n!=x.cap||x.n>65536||(uintptr_t(x.data)&15)||
       !separate(src,144,dst,144)||!separate(src,144,x.data,x.n*48)||!separate(dst,144,x.data,x.n*48)){
        if(logging){if(x.n)++observed.other;else ++observed.empty;}
        return ctor(dst,src);
    }
    // Neither path touches the original input. The new branch consumes only
    // the locked caller's temporary. Keep the previous constructor when off.
    bool source=false;
    u8* result=dst;
    if(battle98::enabled){
        source=battle98::moveHeader(dst,src);
    }else{
        alignas(16) u8 header[144];
        memcpy(header,src,112);memset(header+112,0,32);
        result=ctor(dst,header);
    }
    memcpy(dst+0x78,&x,sizeof x);
    memset(src+0x78,0,sizeof x);
    if(logging){
        auto& a=observed;++a.moved;a.parts+=x.n;a.four+=x.n==4;a.source+=source;
    }
    return result;
}
static void report(ProbeLog& log,u64 up){
    if(!active||!logging)return;
    auto& s=observed;if(!s.empty&&!s.moved&&!s.other)return;
    char b[224];
    snprintf(b,sizeof b,"AREA_PARTS tid=%lu up=%llu moved=%llu empty=%llu fallback=%llu parts=%llu four=%llu",
        GetCurrentThreadId(),up,s.moved,s.empty,s.other,s.parts,s.four);
    log.line(b);
    if(battle98::enabled){
        snprintf(b,sizeof b,"AREA_ROW tid=%lu up=%llu moved=%llu source=%llu",
            GetCurrentThreadId(),up,s.moved,s.source);
        log.line(b);
    }
    s={};
}
static bool install(){
    if(!valid())return false;
    Edit e[]={{first,5,(ptr)reserve},{last,5,(ptr)append}};
    return active=commitEdits(e,2,valid);
}
}
