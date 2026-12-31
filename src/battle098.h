#pragma once
// Included only in parts97. The existing ownership gate covers 541FF0,
// 114210, the actual queue growth routine, and the native weak destructor.
// No extra hook or change to the existing damage dispatcher.
namespace battle98 {
static bool enabled=false;

// At 5422ED the *private temporary*, not the incoming event, owns a weak
// reference acquired at 542200. There are no observable calls between
// the old header copy and temp release: the old zero-length list reserve
// immediately returns, and transfer has already proved the parts exclusive.
// Move this existing weak pin as well. Never touch the outer recipient pin,
// acquire a strong reference, consume a borrowed part list, or copy padding.
static inline bool moveHeader(u8* dst,u8* temp){
    const auto source=get<ptr>(temp,0x18);
    memcpy(dst,temp,4);
    if(source){
        memcpy(dst+0x10,temp+0x10,16);
        memset(temp+0x10,0,16); // 542425 must not release the moved reference.
    }else{
        memset(dst+0x10,0,16); // 114210 canonicalizes a missing control.
    }
    memcpy(dst+0x20,temp+0x20,8);
    memcpy(dst+0x30,temp+0x30,50);
    memcpy(dst+0x64,temp+0x64,8);
    return source!=nullptr;
}
}
