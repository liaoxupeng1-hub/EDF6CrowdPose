#pragma once
// Startup-only recognition of Paniti-T EDF6SwarmPerf 1.0.1 (714e787).
// Never call, edit or retain a pointer to the other plugin.
namespace swarm {
constexpr u32 start=0x542860, size=1344, site=0x542d28, query=0x4322ac;
static bool owned(ptr address,HMODULE mod){
    MEMORY_BASIC_INFORMATION m{};
    return VirtualQuery(address,&m,sizeof m)==sizeof m && m.State==MEM_COMMIT &&
           m.Type==MEM_IMAGE && m.AllocationBase==mod &&
           (m.Protect==PAGE_EXECUTE_READ || m.Protect==PAGE_EXECUTE);
}
static bool recognized(const u8* patch){
    if(patch[0]!=0xe9)return false;
    for(int i=5;i<13;i++)if(patch[i]!=0x90)return false;
    u8 call[5];
    if(!imageRange(query,5)||!read(base+query,call,5)||call[0]!=0xe8)return false;
    u64 entry=u64(base)+query+5+get<int32_t>(call,1);
    u64 filter=u64(base)+site+5+get<int32_t>(patch,1);
    if(filter!=entry+64)return false;
    MEMORY_BASIC_INFORMATION page{};
    u8 buf[64+195];
    if(VirtualQuery(ptr(entry),&page,sizeof page)!=sizeof page ||
       page.AllocationBase!=ptr(entry)||page.State!=MEM_COMMIT||page.Type!=MEM_PRIVATE||
       page.RegionSize<sizeof buf ||
       (page.Protect!=PAGE_EXECUTE_READWRITE&&page.Protect!=PAGE_EXECUTE_READ)||
       !read(ptr(entry),buf,sizeof buf))return false;
    const u8 abs[]={0xff,0x25,0,0,0,0};
    if(memcmp(buf,abs,sizeof abs))return false;
    u8* f=buf+64;
    if(get<ptr>(f,19)!=base+0x542ffc || get<ptr>(f,173)!=base+0x542d35 ||
       get<ptr>(f,187)!=base+0x542ffc)return false;
    auto mod=GetModuleHandleW(L"EDF6SwarmPerf.dll");
    auto q=get<ptr>(buf,6),s=get<ptr>(f,98);
    if(!mod || !GetProcAddress(mod,"EML6_Load") || q==s || !owned(q,mod) || !owned(s,mod))return false;
    // Only mask the four previously checked absolute pointers in a private snapshot.
    for(unsigned offset: {19u,98u,173u,187u})memset(f+offset,0,8);
    u64 h=14695981039346656037ULL;
    for(unsigned i=0;i<195;i++)h=(h^f[i])*1099511628211ULL;
    return h==0x15967ab907daddf6ULL;
}
static bool collector(bool* detected){
    u8 bytes[size];
    if(detected)*detected=false;
    if(!imageRange(start,size)||!read(base+start,bytes,size))return false;
    auto p=bytes+(site-start);
    constexpr u8 stock[]={0x48,0x3b,0x85,0xb8,3,0,0,0x0f,0x84,0xc7,2,0,0};
    const bool modified=memcmp(p,stock,sizeof stock)!=0;
    if(modified){
        if(!recognized(p))return false;
        memcpy(p,stock,sizeof stock);
    }
    u32 hash=2166136261U;
    for(auto b:bytes)hash=(hash^b)*16777619U;
    if(hash!=0x9740e3d7)return false;
    if(detected)*detected=modified;
    return true;
}
}
