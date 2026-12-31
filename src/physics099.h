#pragma once
// Both validated explosion passes inspect the same kind of property table.
// The two and four-cell prefixes stay inline. Continue at the first unseen
// cell instead of asking the native lookup to probe the same prefix again.
// Keep the native tail for longer clusters. No state spans IDs or callbacks.
namespace area99 {
struct Extra {u64 continued[2],fallback[2];};
static thread_local Extra extra{};
static void report(ProbeLog& log,u64 up){
    auto& c=extra;
    if(!(c.continued[0]|c.continued[1]))return;
    char b[256];
    snprintf(b,sizeof b,"AREA_TAIL tid=%lu up=%llu first=%llu second=%llu first_native=%llu second_native=%llu",
          GetCurrentThreadId(),up,c.continued[0],c.continued[1],c.fallback[0],c.fallback[1]);
    log.line(b);c={};
}
template<u16 Key,unsigned Prefix>
static __attribute__((always_inline)) inline u8** property(u8* reader,u32 id,u32 index,u8* map,u32 mask){
    static_assert(Prefix==2||Prefix==4);
    static_assert(Key==0||Key==2||Key==0x8001);
    constexpr u32 hash=__builtin_bswap32(u32(Key)*0x9e3779b1u);
    const u32 home=hash&mask;
    auto cell=map+size_t(home)*16;
    auto key=get<u16>(cell,0);
    if(key!=Key){
        if(key==0xffffu)return nullptr;
        for(u32 i=1;;++i){
            cell=map+size_t((home+i)&mask)*16;
            key=get<u16>(cell,0);
            if(key==Key)break;
            if(key==0xffffu)return nullptr;
            if(i==Prefix-1){
                if(mask<7)return bullet::Property(base+0xdab360)(reader,id,Key,8);
                if(logging)++extra.continued[Prefix==2];
                for(u32 j=Prefix;;++j){
                    cell=map+size_t((home+j)&mask)*16;
                    key=get<u16>(cell,0);
                    if(key==Key)break;
                    if(key==0xffffu)return nullptr;
                    if(j==7){
                        if(logging)++extra.fallback[Prefix==2];
                        return bullet::Property(base+0xdab360)(reader,id,Key,8);
                    }
                }
                break;
            }
        }
    }
    const auto column=get<u8*>(cell,8);
    if(!column||index>=get<u32>(column,24))return nullptr;
    if(!(get<u32>(get<u8*>(column,8),(index>>5)*4)&(1u<<(index&31))))return nullptr;
    return reinterpret_cast<u8**>(get<u8*>(column,32)+size_t(index)*8);
}
}
