#pragma once
// Included inside namespace ant. A view is valid only during the current
// synchronous compact() call. The 0.5.1 owner check remains authoritative.
namespace batch {
static bool enabled=false;
static std::atomic<bool> seen{},fallback{};
constexpr Range signatures[]={
    {0xdac200,52,0x89a675ae},{0xdab360,153,0xa4fce416},{0xe3e770,113,0xd628eb13}
};
static bool valid(){
    for(auto s:signatures)if(!crowd::sig(s.r,s.n,s.h))return false;
    return get<ptr>(base,0x18bc9c0+0x68)==base+0xdac200 &&
        get<ptr>(base,0x18bc9c0+0xe8)==base+0xdab360;
}
struct Column {
    const u8 *bits,*values;
    u32 count;
    bool open(u8* map,u16 key){
        // Resolve the property by the native lookup, not an assumed bucket.
        using Lookup=u8**(*)(u8*,const u16*,u8**);
        u8* empty=nullptr;
        auto p=*Lookup(base+0xe3e770)(map,&key,&empty);
        if(!aligned(p))return false;
        count=get<u32>(p,24);
        bits=get<u8*>(p,8);
        values=get<u8*>(p,32);
        return count>0 && count<=0x1000000 && bits && !(uintptr_t(bits)&3) && aligned(values);
    }
    u8* readAt(u32 i) const {
        if(i>=count || !(get<u32>(bits,(i>>5)*4)&(1u<<(i&31))))return nullptr;
        return get<u8*>(values,i*8);
    }
};
struct View {
    u8 *bodies;
    u32 count;
    Column handles,owners;
    bool open(u8* world){
        auto h=get<u8*>(world,0x58);
        if(!aligned(h)||get<ptr>(h,0x20)!=base+0x18bc9c0)return false;
        auto q=h+0x20;
        count=get<u32>(q,0x20);bodies=get<u8*>(q,0x18);
        return count>0&&count<=0x1000000&&aligned(bodies)&&
            handles.open(q+0xb8,0x8001)&&owners.open(q+0xb8,0);
    }
    u8* resolve(u8* world,u32 id) const {
        u32 i=id&0xffffff;
        if(i>=count||i==0xffffff)return nullptr;
        auto b=bodies+size_t(i)*176;
        if(!(b[84]&3)||get<u32>(b,80)!=id)return nullptr;
        auto handle=handles.readAt(i);
        if(!aligned(handle)||get<u8*>(handle,0x100)!=world||get<u32>(handle,0xf0)!=id)return nullptr;
        return owners.readAt(i);
    }
};
static inline int scan(const View& view,const Request& r,int team){
    u32 k=0;
    for(u32 i=0;i<r.n;i++){
        u32 id=r.ids[i];
        auto other=view.resolve(r.world,id);
        if(!liveAnt(other)||get<int>(other,0x314)!=team)r.keep[k++]=id;
        if(i==7&&k==8)return r.n;
    }
    return int(k);
}
}
