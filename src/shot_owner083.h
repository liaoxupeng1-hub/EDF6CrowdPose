#pragma once
// Inside bullet. The projectile's own CustomCollector only. One accepted
// broadphase callback still describes one live handle. The handle lookup and
// its owner lookup are adjacent, with no interposed game operation on the
// pinned reader. Do not retain either result, even when IDs repeat.
namespace owner83 {
constexpr u32 lookupSite=0x232ad5,castSite=0x232b17,source=0x2006450,dest=0x2006400;
constexpr u32 importSite=0x1756098,thunk=0x12da7aa;
using Cast=u8*(*)(u8*,int,u8*,u8*,int);
static bool classes=false,observe=false,allowAbsent=false;
static ptr systemCast=nullptr;
static bool check(){
    return groupOK()&&crowd::sig(lookupSite,18,0x03405fcc)&&
        crowd::sig(castSite,5,0xd08d2ab4)&&crowd::sig(thunk,6,0xc5f09dce)&&
        crowd::sig(dest+16,20,0x0f031dd9)&&crowd::sig(source+16,27,0x6af8f17c);
}
// Only the result "this complete object's public primary base is at +0"
// can be learned. Store a vtable RVA, never an actor or a cast failure.
// Dynamically created tables, constructor adjustments and virtual paths
// cannot be learned. A direct runtime check precedes enrollment.
static constexpr u32 begin=0x1755000,limit=0x1f5379c;
static bool stat(u32 off,u32 bytes){
    return off>=begin&&off<limit&&bytes<=limit-off&&imageRange(off,bytes);
}
static std::atomic<u32> tags[2048]{};
static __attribute__((noinline)) bool primary(u32 vt){
    if((vt&7)||vt<8||!stat(vt-8,16))return false;
    const auto addr=get<uintptr_t>(base,vt-8)-uintptr_t(base);
    if(addr>=limit||!stat(u32(addr),24))return false;
    const auto col=base+addr;
    if(get<u32>(col,0)!=1||get<u32>(col,20)!=addr||get<u32>(col,4)||get<u32>(col,8))return false;
    auto c=get<u32>(col,16);
    if(!stat(c,16))return false;
    auto n=get<u32>(base+c,8),a=get<u32>(base+c,12);
    if(!n||n>64||!stat(a,n*4))return false;
    u32 origin=n,match=n,ends=0;
    for(u32 i=0;i<n;i++){
        const auto b=get<u32>(base+a,i*4);
        if(!stat(b,28))return false;
        u32 type=get<u32>(base,b);
        if(type!=source&&type!=dest)continue;
        if(get<int>(base,b+8)||get<int>(base,b+12)!=-1||get<int>(base,b+16)||
           get<u32>(base,b+20)!=0x40)return false;
        if(type==source){
            if(origin!=n)return false;
            origin=i;
        }else{
            if(match!=n||get<u32>(base,b+4)>=n-i)return false;
            match=i;ends=i+get<u32>(base,b+4);
        }
    }
    return match<origin&&origin<n&&origin<=ends;
}

// The only eligible negative result is a complete primary SceneObject
// whose fixed, nonvirtual base list contains no GameObjectBase descriptor.
// The pinned image supplies the table/locator pairs and the class metadata
// fingerprints. A failed runtime cast by itself never admits a type.
namespace static88 {
struct Key {u32 table,col,hash;};
static constexpr Key keys[]={
    {0x176a3e8,0x1c41fb8,0x69570366},{0x176a650,0x1c422b8,0xa0212444},{0x176a9f0,0x1c42430,0x843f3fd},
    {0x176b0a8,0x1c432e0,0xb2731586},{0x176b268,0x1c43478,0x54b788ef},{0x176b458,0x1c435b8,0x16d9fc9f},
    {0x176b6a8,0x1c43980,0x45301181},{0x176b818,0x1c43a40,0x1f6def82},{0x176bb40,0x1c43eb0,0x30843e3b},
    {0x179e048,0x1c50258,0x9a126d61},{0x179e368,0x1c50ca0,0x5d506eef},{0x179ec28,0x1c50fe0,0x2ae9b28},
    {0x179ed48,0x1c51210,0xd38d3165},{0x179efc8,0x1c514a8,0x3c9a6be5},{0x179f130,0x1c51668,0xc0d98c98},
    {0x179f230,0x1c51970,0xd46e5e51},{0x179f3f8,0x1c51c30,0x4469d1e3},{0x179f5c8,0x1c51ee8,0x28c08dff},
    {0x179f818,0x1c52180,0x5b29f4e7},{0x179f908,0x1c52270,0xaaa44518},{0x179fa48,0x1c52450,0xb71f1ea8},
    {0x179fb48,0x1c52640,0xa150481a},{0x179fcb0,0x1c52878,0x67923698},{0x179feb8,0x1c52b68,0x1be32f01},
    {0x179ff78,0x1c52c60,0x3ecedc8c},{0x17a00b0,0x1c52e60,0xda7fa4cd},{0x17a0278,0x1c53150,0x4ec8c619},
    {0x17a0348,0x1c53240,0xffa0d9ea},{0x17a08c8,0x1c533f8,0x2d8e0a78},{0x17a0a28,0x1c535e8,0xe75be7aa},
    {0x17a0bc0,0x1c53828,0xd4e5bd7d},{0x17a0e38,0x1c53a18,0x8320f63f},{0x17a0fc0,0x1c53cd0,0xb12e0dd2},
    {0x17a11e8,0x1c53f40,0x62a35bad},{0x17a1348,0x1c54130,0x452b0c14},{0x17a14f8,0x1c54370,0x5a2ac80f},
    {0x17a16e8,0x1c54658,0x762d8936},{0x17a17e0,0x1c548d0,0x70094967},{0x17a1c10,0x1c54cf0,0x81343859},
    {0x17a1e28,0x1c54fe0,0x4bbba6cb},{0x17a1f60,0x1c55250,0xa8c56515},{0x17a20f8,0x1c55440,0x796146b8},
    {0x17a2710,0x1c55630,0xcd1de18c},{0x17a28f0,0x1c55920,0x91f62d9b},{0x17a29b0,0x1c55a10,0x21c02e96},
    {0x17a2c48,0x1c55d88,0x4213a53e},{0x17a2cf0,0x1c55e48,0xa74bc172},{0x17a2e98,0x1c56110,0x31151dae},
    {0x17a2f58,0x1c56200,0x382c0c95},{0x17a3068,0x1c56348,0xb1857006},{0x17a31e0,0x1c56588,0xeb919eed},
    {0x17a33d0,0x1c56828,0xadaa6c2a},{0x17a3520,0x1c56a20,0x4e0089b},{0x17a38e8,0x1c56d18,0x70535676},
    {0x17a39a8,0x1c56e08,0xae718218},{0x17a3b98,0x1c57000,0x4ff234e9},{0x17a3c90,0x1c57188,0x39092eb6},
    {0x17a3d88,0x1c572f8,0x403189e6},{0x17a3f78,0x1c576b0,0xf7fa3905},{0x17a4038,0x1c577a0,0xa28e86ee},
    {0x17a40f8,0x1c57898,0x7efe850f},{0x17a4298,0x1c57b90,0x9e4ea667},{0x17a4358,0x1c57c80,0x4ff3a842},
    {0x17a4498,0x1c57e78,0xf17feaab},{0x17a45e8,0x1c58068,0x6c0f46cc},{0x17a47d0,0x1c58358,0x864c87a6},
    {0x17a4890,0x1c584c8,0xb7f1927e},{0x17a4ae0,0x1c58850,0x1bddd23},{0x17a4f30,0x1c58c80,0xe3531d41},
    {0x17a5028,0x1c58ec0,0x60546983},{0x17a5170,0x1c59080,0xee9e9c54},{0x17a5658,0x1c59608,0xebb19170},
    {0x17a5830,0x1c598c8,0xfa4e0841},{0x17a58f0,0x1c59a38,0xcaa27f08},{0x17a5b38,0x1c59c30,0xf947b2e8},
    {0x17a5cd0,0x1c59e78,0xfee99ca},{0x17a5da8,0x1c59f68,0x34a8d861},{0x17a5f98,0x1c5a1a0,0x211ea815},
    {0x17a6068,0x1c5a328,0x43559b1e},{0x17a6158,0x1c5a4b8,0x4af08f8b},{0x17a6268,0x1c5a6a0,0xa5813244},
    {0x17a6378,0x1c5a860,0xbe13f582},{0x17a6478,0x1c5aa20,0xd9651},{0x17a6578,0x1c5abe0,0x7746bc09},
    {0x17a6678,0x1c5ada0,0xc1cd6e93},{0x17a6778,0x1c5af30,0xa119729f},{0x17a6880,0x1c5b0f0,0x57a5faf4},
    {0x17a6978,0x1c5b2b0,0xa6029b0f},{0x17a6a28,0x1c5b370,0x212eda01},{0x17a6b28,0x1c5b550,0xb9c1d906},
    {0x17a6d58,0x1c5b8b8,0xc9df40d0},{0x17a6dd8,0x1c5b940,0x273e018f},{0x17a6f60,0x1c5bbf8,0xe41cc06d},
    {0x17a7110,0x1c5be20,0x46806998},{0x17a7270,0x1c5bfe0,0x6f02776f},{0x17a7678,0x1c5c1d0,0x953a3ff8},
    {0x17a7700,0x1c5c0a0,0xcf8ba5f2},{0x17a79a0,0x1c5c320,0xf131faee},{0x17a7b10,0x1c5c5d8,0x742f9b1a},
    {0x17a7c10,0x1c5c818,0x41fe9a1a},{0x17a7d78,0x1c5ca58,0x87c52db5},{0x17a8048,0x1c5cc98,0x727110cb},
    {0x17a8478,0x1c5cfd8,0x453ec068},{0x17a85e8,0x1c5d290,0x499a177d},{0x17a8698,0x1c5d318,0xc25a9a66},
    {0x17a8788,0x1c5d450,0xcd2ba82f},{0x17a8840,0x1c5d608,0x35c44c4d},{0x17a8930,0x1c5d910,0x5e89aadd},
    {0x17a8b58,0x1c5dcd0,0xe37d91c8},{0x17a8be0,0x1c5db98,0x4b948433},{0x17a8d08,0x1c5ded8,0x6240a5b6},
    {0x17a8da8,0x1c5df60,0x76fd5dd7},{0x17a8e58,0x1c5dfe8,0x2fe1537f},{0x17a8f08,0x1c5e120,0x435c98e0},
    {0x17a8f88,0x1c5e2a8,0xc3b1e668},{0x17a90b8,0x1c5e588,0x4bc0714e},{0x17a91c8,0x1c5e640,0xaa39e702},
    {0x17a92a8,0x1c5e7f8,0x5ffd0d13},{0x17a9338,0x1c5e930,0x5b8e1a2},{0x17a9418,0x1c5e9e8,0x8f0bc670},
    {0x17ad8f8,0x1c61630,0xd1b2a2d1},{0x17bace0,0x1c6ccc8,0x2c26894d},{0x17badb0,0x1c6cf38,0xe72ee117},
    {0x17bb348,0x1c6d4a0,0x7f187def},{0x17bb518,0x1c6d658,0xff556b71},{0x17bb648,0x1c6d7e0,0x3809ba7e},
    {0x17bc3d8,0x1c6e040,0x7dc34ad2},{0x17c0090,0x1c70bd0,0xf2931471},{0x17c0f88,0x1c715b0,0x30854aeb},
    {0x17c11f8,0x1c71900,0xc68f3fac},{0x17c1490,0x1c71b48,0xdaf43bb5},{0x17c1918,0x1c71e98,0x20fe1710},
    {0x17c3b50,0x1c731f8,0x881af84},{0x17c3bb8,0x1c73280,0x3ec7b687},{0x17c3c20,0x1c73310,0xe67e9529},
    {0x17c3c88,0x1c733a0,0x82bfa9d2},{0x17c3cf0,0x1c73430,0xa22db1af},{0x17c3d98,0x1c734c0,0xda03bd31},
    {0x17c4308,0x1c73dc0,0xb20408f},{0x17c4428,0x1c73d70,0xb212c6d5},{0x17c4920,0x1c73ff8,0x8550b126},
    {0x17c4b50,0x1c74238,0x1aa8830},{0x17d20f0,0x1c7e338,0x21113188},{0x17d4378,0x1c7fbb0,0x1d1a49e5},
    {0x17d4478,0x1c7fd68,0x95589d55},{0x17d46e0,0x1c7ffb8,0x61315c2c},{0x17d5cb8,0x1c81b68,0x9f76b415},
    {0x17d85c8,0x1c84c00,0x28d8c819},{0x17def00,0x1c89ac0,0x6cb5d6b0},{0x17e1cb0,0x1c8b350,0x9520ceb7},
    {0x17e1f00,0x1c8b640,0x98e442},{0x17e2130,0x1c8b8d0,0x89826600},{0x17e22b8,0x1c8bac8,0x157e564b},
    {0x17e25e8,0x1c8bf28,0x5399e0dd},{0x17e3328,0x1c8c350,0xd56c1587},{0x17e3590,0x1c8c5e0,0x61f01a8d},
    {0x17e36e0,0x1c8c688,0x6647c4c9},{0x17e3830,0x1c8c6b0,0x8f331c6a},{0x17e3af0,0x1c8c950,0xfcc51120},
    {0x17e3d50,0x1c8cae0,0x561a204e},{0x17e3f18,0x1c8cbf0,0xe0ba77b},{0x17e40a0,0x1c8cc88,0xc704cecb},
    {0x17e42a0,0x1c8cd98,0x81914068},{0x17e45e8,0x1c8cf28,0xae321b74},{0x17e4750,0x1c8cfb8,0x64f78f85},
    {0x17e4908,0x1c8d1c8,0xb9dfaec9},{0x17e4a80,0x1c8d260,0xb81b77d9},{0x17e4dc8,0x1c8d470,0x629eb590},
    {0x17e4fb0,0x1c8d608,0xc2e85b21},{0x17e51a0,0x1c8d818,0x18c81bf3},{0x17e5440,0x1c8da28,0x6ff135dc},
    {0x17e57d8,0x1c8dcb8,0x1de63f27},{0x17e5950,0x1c8dd50,0xee348c89},{0x17e5b60,0x1c8de60,0xe855d356},
    {0x17e5e40,0x1c8e170,0x7e5adb3f},{0x17e5fa8,0x1c8e2f0,0xefe1999a},{0x17e6120,0x1c8e388,0xaca806f2},
    {0x17e6320,0x1c8e530,0x8b469654},{0x17e7890,0x1c8fea0,0xaa7c914b},{0x17f1918,0x1c9cb48,0xe83abce4},
    {0x17f19e8,0x1c9cc88,0xf0152986},{0x17f1d10,0x1c9cf00,0x93aebc76},{0x17f1da8,0x1c9cfb8,0x6c7f3f92},
    {0x17f1e98,0x1c9d070,0xaa85f9b3},{0x17f1f18,0x1c9d128,0x68b67177},{0x17f2010,0x1c9d2e0,0xe6303262},
    {0x1811f00,0x1cb83b8,0x5b829af2},{0x1812080,0x1cb85c0,0xe7d5c137},{0x1ae1e70,0x1cf8e58,0x261e93e},
    {0x1ae52f8,0x1cfcb18,0x24ed0228},
};
static constexpr unsigned bucket(u32 tag){return u32(tag*0xceeec145u)>>21;}
struct Certificate {u32 table=0,col=0;u64 types=0;std::atomic<bool> verified{false};};
static Certificate slots[2048]{};
static bool constant(u32 at,u32 n){
    if(!stat(at,n))return false;
    MEMORY_BASIC_INFORMATION r{};
    auto p=base+at;
    return VirtualQuery(p,&r,sizeof r)==sizeof r&&r.State==MEM_COMMIT&&r.Type==MEM_IMAGE&&
        r.AllocationBase==base&&r.Protect==PAGE_READONLY&&r.RegionSize>=n&&
        uintptr_t(p)-uintptr_t(r.BaseAddress)<=r.RegionSize-n;
}
static bool unrelated(const Key& k){
    if(!constant(k.table-8,16)||get<ptr>(base,k.table)!=base+0x118a620||
       get<ptr>(base,k.table-8)!=base+k.col||!constant(k.col,24))return false;
    const auto col=base+k.col;
    if(get<u32>(col,0)!=1||get<u32>(col,20)!=k.col||get<u64>(col,4))return false;
    auto c=get<u32>(col,16);
    if(!constant(c,16)||get<u32>(base+c,0)||get<u32>(base+c,4)>1)return false;
    auto n=get<u32>(base+c,8),a=get<u32>(base+c,12);
    if(n<2||n>8||a!=c+24||!constant(a,n*4))return false;
    u32 hash=2166136261u;
    auto mix=[&](u32 off,u32 len){for(u32 i=0;i<len;++i)hash=(hash^base[off+i])*16777619u;};
    mix(k.col,24);mix(c,16);mix(a,n*4);
    unsigned origin=0;
    for(u32 i=0;i<n;i++){
        const auto b=get<u32>(base+a,i*4);
        if(!constant(b,28)||get<int>(base,b+12)!=-1||get<int>(base,b+16))return false;
        auto attr=get<u32>(base,b+20);
        if(attr!=0x40u&&attr!=0x4du)return false;
        const auto type=get<u32>(base,b);
        if(type<0x2006400||type>0x20a4038||!imageRange(type,80)||get<ptr>(base,type)!=base+0x1af55b0)return false;
        if(!i&&(get<u32>(col,12)!=type||get<u32>(base,b+4)!=n-1||get<u32>(base,b+24)!=c))return false;
        if(type==dest||!memcmp(base+type+17,base+dest+17,20))return false;
        if(type==source){
            if(get<u32>(base,b+8)||attr!=0x40u)return false;
            ++origin;
        }else if(!memcmp(base+type+17,base+source+17,26))return false;
        const auto z=(const u8*)memchr(base+type+16,0,64);
        if(!z)return false;
        mix(b,28);mix(type+16,u32(z-(base+type+16))+1);
    }
    return origin==1&&hash==k.hash;
}
// Initialization only. Store RVAs, never object or owner addresses.
static bool initialize(){
    const DWORD saved=GetLastError();
    unsigned count=0;
    for(auto& k:keys){
        auto& r=slots[bucket(k.table)];
        r.table=k.table;r.col=0;
        if(!unrelated(k))continue;
        r.col=k.col;r.types=get<u64>(base,k.col+12);++count;
    }
    SetLastError(saved);
    return count!=0;
}
static inline bool live(const Certificate& r,u32 vt){
    return r.table==vt&&get<ptr>(base,vt-8)==base+r.col&&
           get<ptr>(base,vt)==base+0x118a620&&get<u64>(base,r.col+12)==r.types&&
           get<u32>(base,u32(r.types>>32)+12)==u32(r.types>>32)+24;
}
}

static inline bool knownRuntime(){
    return systemCast&&get<ptr>(base,importSite)==systemCast&&
        get<u32>(base,thunk)==0xb8e825ffu&&get<u16>(base,thunk+4)==0x47u;
}
static inline ptr resolveRuntime(){
    auto crt=GetModuleHandleW(L"vcruntime140.dll");
    auto dyn=crt?GetProcAddress(crt,"__RTDynamicCast"):nullptr;
    auto live=get<ptr>(base,importSite);
    return dyn&&(ptr)dyn==live?live:nullptr;
}
template<bool Watch>
static __attribute__((noinline)) u8* cast(u8* obj,int off,u8* src,u8* dst,int isRef){
    const auto fallback=Cast(base+thunk);
    auto ticket=Watch&&shotProfile::watching.load(std::memory_order_relaxed)?shotProfile::active:nullptr;
    bool local=ticket&&ticket->expect==uintptr_t(obj)&&obj;
    if(local){++ticket->typed;ticket->expect=0;}
    if(!obj||off||isRef||src!=base+source||dst!=base+dest||!knownRuntime())
        return fallback(obj,off,src,dst,isRef);
    auto native=[&](){
        auto v=fallback(obj,off,src,dst,isRef);
        if constexpr(Watch)if(local&&!v)++ticket->nullNative;
        return v;
    };
    if(local&&ticket->control)return native();
    const uintptr_t tag=get<uintptr_t>(obj,0)-uintptr_t(base);
    if(tag>=limit||tag<begin)return native();
    auto& entry=tags[(tag>>3)&2047u];
    if(entry.load(std::memory_order_relaxed)==tag){
        if(local)++ticket->shortcut;
        return obj;
    }
    if(allowAbsent){
        auto& r=static88::slots[static88::bucket(u32(tag))];
        if(r.table==tag){
            // A changed static table must never train the existing positive
            // cache, even when the runtime temporarily returns its input.
            if(!r.col||!static88::live(r,u32(tag)))return native();
            if(r.verified.load(std::memory_order_relaxed)){
                if constexpr(Watch)if(local)++ticket->nullFast;
                return nullptr;
            }
            auto answer=native();
            if(!answer&&get<ptr>(obj,0)==base+tag&&knownRuntime()&&static88::live(r,u32(tag)))
                r.verified.store(true,std::memory_order_relaxed);
            return answer;
        }
    }
    auto actual=native();
    if(actual==obj&&primary(u32(tag)))entry.store(u32(tag),std::memory_order_relaxed);
    return actual;
}
static __attribute__((noinline)) u8* stock(u8* sys,u32 id,u8** result){
    *result=ant::Body(base+0x11ad2e0)(sys,id);
    return ant::Owner(base+0x108200)(*result);
}
static inline bool pair(u8* sys,u32 id,u8** result,u8*& owner){
    auto world=get<u8*>(sys,0x58);
    if(!world||get<ptr>(world,32)!=base+readerVT||
       get<ptr>(base,readerVT+0x68)!=base+0xdac200||
       get<ptr>(base,readerVT+0xe8)!=base+0xdab360)return false;
    auto table=world+32;
    const auto index=id&0xffffffu;
    auto items=get<u8*>(table,24);
    if(index==0xffffffu||!items||index>=get<u32>(table,32))return false;
    auto body=items+size_t(index)*176;
    if(!(body[84]&3)||get<u32>(body,80)!=id)return false;
    auto map=get<u8*>(table,0xb8);
    auto mask=get<u32>(table,0xc4);
    if(!map||!mask||mask>65535||(mask&(mask+1u)))return false;
    auto p=shotField<0x8001>(table,id,index,map,mask);
    auto h=p?get<u8*>((u8*)p,0):nullptr;
    if(!h||get<u8*>(h,0x100)!=sys||get<u32>(h,0xf0)!=id)return false;
    auto q=shotField<0>(table,id,index,map,mask);
    *result=h;
    owner=q?get<u8*>((u8*)q,0):nullptr;
    return true;
}
template<bool Watch>
static __attribute__((noinline,used)) u8* lookup(u8* sys,u32 id,u8** result,u8* collector){
    auto ticket=Watch&&shotProfile::watching.load(std::memory_order_relaxed)?shotProfile::active:nullptr;
    if(ticket&&ticket->receiver!=collector)ticket=nullptr;
    u8* owner=nullptr;
    bool combined=(!ticket||!ticket->control)&&pair(sys,id,result,owner);
    if(!combined)owner=stock(sys,id,result);
    if(ticket){
        ++ticket->candidates;ticket->joined+=combined;
        ticket->objects+=owner!=nullptr;ticket->expect=uintptr_t(owner);
    }
    return owner;
}
// R14 = collector, [caller RSP+20] is dead until the downstream RTTI call.
// This writes a handle there and returns the current owner in RAX. The
// caller restores R15 and zeros EBP before the original owner test.
template<bool Watch>static __attribute__((naked,noinline)) void enter(){
    asm volatile("lea 0x28(%%rsp),%%r8\n\tmov %%r14,%%r9\n\tjmp %c0"::"i"(lookup<Watch>));
}
static bool install(){
    if(!check())return false;
    systemCast=classes?resolveRuntime():nullptr;
    classes=classes&&knownRuntime();
    allowAbsent=classes&&allowAbsent&&static88::initialize();
    Edit e[]={{addSite,5,(ptr)append},{lookupSite,18,observe?(ptr)enter<true>:(ptr)enter<false>},
              {castSite,5,observe?(ptr)cast<true>:(ptr)cast<false>}};
    auto verify=[](){return check()&&(!classes||knownRuntime());};
    if(!commitEdits(e,classes?3:2,verify))return false;
    shotProfile::typeCounters=allowAbsent&&observe;
    return true;
}
}
