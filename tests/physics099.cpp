// Range collector live property equivalence. Built as a separate executable.
#define wmain projectile099_main
#include "projectile.cpp"
#include "loader082.inc"
#undef wmain

namespace check99 {

using namespace shots;
static void validate(){
    // Three native hash start locations with wraparound clusters on
    // 8, 16 and 32-cell tables, including absent columns and occupied empty slots.
    constexpr u16 keys[]={0,2,0x8001};
    unsigned checked=0;
    alignas(16) u8 map[32*16];
    for(u32 size:{8u,16u,32u})for(u16 key:keys){
        u32 mask=size-1;
        for(unsigned until=0;until<size;until++){
            systemSetup();
            put(r,0xb8,map+0);put(r,0xc4,mask);
            unsigned bucket=__builtin_bswap32(u32(key)*0x9e3779b1u)&mask;
            memset(map,255,sizeof map);
            for(unsigned i=0;i<until;++i){
                auto slot=((bucket+i)&mask)*16u;
                put(map,slot,u16(1000+i));
                put(map,slot+8,groups.meta);
            }
            auto h=((bucket+until)&mask)*16u;
            for(unsigned installed=0;installed<2;installed++){
                if(installed){
                    put(map,h,key);
                    put(map,h+8,parts.meta);
                }
                for(unsigned row:{0u,1u,31u,32u,33u,M-1u})for(unsigned present:{0u,1u}){
                    auto& word=parts.bits[row>>5];auto bit=1u<<(row&31);
                    word=present?word|bit:word&~bit;
                    const auto id=input[row];
                    auto orig=bullet::Property(base+0xdab360)(r,id,key,8);
                    auto mine=key==2?area99::property<2,4>(r,id,row,map,mask):
                              key==0?area99::property<0,2>(r,id,row,map,mask):
                              area99::property<0x8001,4>(r,id,row,map,mask);
                    assert(orig==mine);++checked;
                    if(key==0x8001){
                        auto alt=area99::property<0x8001,2>(r,id,row,map,mask);
                        assert(orig==alt);++checked;
                    }
                }
            }
        }
    }
    assert(checked==5376);
    printf("PASS %u property combinations with live bit changes, tails, bounds, key collisions and wrap.\n",checked);
}
}
int wmain(int argc,wchar_t** argv){
    assert(argc==2);
    process=GetCurrentProcess();
    assert(loadImage((u8*)LoadLibraryExW(argv[1],nullptr,DONT_RESOLVE_DLL_REFERENCES)));
    attachVisibility(argv[1]);
    check99::validate();
    return 0;
}
