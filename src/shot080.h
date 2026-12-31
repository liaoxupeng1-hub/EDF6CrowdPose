#pragma once
// Included by bullet.h. Operate only on the current specialized collector;
// no table, body pointer or result survives an invocation. The pinned
// reader and property helper are verified by groupOK + ant::batch::valid.
template<u16 Key>
static __attribute__((always_inline)) inline u8** shotField(u8* reader,u32 id,u32 index,u8* map,u32 mask){
    // Resolve up to two neighboring keys while both lookups still use
    // this reader. Leave longer probe chains to the original lookup.
    constexpr u32 hash=__builtin_bswap32(u32(Key)*0x9e3779b1u);
    const u32 home=hash&mask;
    auto cell=map+size_t(home)*16;
    u16 found=get<u16>(cell,0);
    if(found!=Key){
        if(found==0xffffu)return nullptr;
        cell=map+size_t((home+1)&mask)*16;
        if(get<u16>(cell,0)!=Key)return Property(base+0xdab360)(reader,id,Key,8);
    }
    const auto column=get<u8*>(cell,8);
    if(!column||index>=get<u32>(column,24))return nullptr;
    const auto words=get<u8*>(column,8);
    if(!(get<u32>(words,(index>>5)*4)&(1u<<(index&31))))return nullptr;
    return reinterpret_cast<u8**>(get<u8*>(column,32)+size_t(index)*8);
}
static __attribute__((always_inline)) inline bool resolveGroup(u8* r,u8* sys,u32 id,u8**& slot){
    if(!sys||get<u8*>(sys,0x68)!=r-32)return false;
    const u32 row=id&0xffffffu;
    if(row==0xffffffu||row>=get<u32>(r,0x20))return false;
    const auto bodies=get<u8*>(r,0x18);
    if(!bodies)return false;
    const auto b=bodies+size_t(row)*176;
    if(!(b[84]&3)||get<u32>(b,80)!=id)return false;
    const auto map=get<u8*>(r,0xb8);
    const u32 mask=get<u32>(r,0xc4);
    if(!map||!mask||mask>0xffffu||(mask&(mask+1u)))return false;
    auto part=shotField<0x8001>(r,id,row,map,mask);
    if(!part)return false;
    auto h=get<u8*>(reinterpret_cast<u8*>(part),0);
    if(!h||get<u8*>(h,0x100)!=sys+16||get<u32>(h,0xf0)!=id)return false;
    slot=shotField<1>(r,id,row,map,mask);
    return true;
}
