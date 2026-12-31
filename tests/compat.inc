// Optional external fixture. Run only the installer on a private PE mapping.
namespace compatTest {
static u8 branch[13],call[5];
static u8* filter;
static void attach(){
    auto mod=LoadLibraryW(L"build\\ref\\EDF6SwarmPerf.dll");
    assert(mod);
    auto symbol=GetProcAddress(mod,"EML6_Load");
    decltype(&EML6_Load) fn;
    memcpy(&fn,&symbol,sizeof fn);
    PluginInfo status{};
    assert(fn && fn(&status) && u32(status.pluginVersion)==0x10001);
    memcpy(branch,base+swarm::site,13);
    memcpy(call,base+swarm::query,5);
    filter=bridge<u8*>(swarm::site);
    bool seen=false;
    assert(!crowd::sig(swarm::start,swarm::size,0x9740e3d7));
    assert(swarm::collector(&seen)&&seen);
}
static void intact(){
    assert(match(swarm::site,branch,13)&&match(swarm::query,call,5));
    bool seen=false;
    assert(swarm::collector(&seen)&&seen);
}
static void reject(){
    using namespace swarm;
    assert(impact::valid());
    for(auto where:{site-1,site,site+1,site+5,site+12,site+13,query,query+1,start,start+size-1}){
        u8 prev=base[where],v=prev^1;
        checks::patchTail(where,&v,1);assert(!impact::valid());
        checks::patchTail(where,&prev,1);assert(impact::valid());
    }
    for(int i=-64;i<195;i++){
        if((i>=-58&&i<0)||(i>=98&&i<106))continue;
        filter[i]^=1;assert(!impact::valid());filter[i]^=1;
    }
    auto save=get<ptr>(filter,98);
    put(filter,98,base+0x542860);assert(!impact::valid());
    put(filter,98,get<ptr>(filter-64,6));assert(!impact::valid());
    put(filter,98,save);
    DWORD old,tmp;
    assert(VirtualProtect(filter,195,PAGE_NOACCESS,&old));
    assert(!impact::valid());
    assert(VirtualProtect(filter,195,old,&tmp));
    const u8 orig[]={0xe8,0x4f,0x78,0xff,0xff};
    checks::patchTail(query,orig,5);assert(!impact::valid());
    checks::patchTail(query,call,5);assert(impact::valid());
    intact();
    puts("PASS original 0.4.0 hash conflict reproduced; damaged jumps, stub, destinations, permissions, missing pair and neighbor edits rejected");
}
}
