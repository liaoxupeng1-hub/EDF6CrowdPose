// Current DLL and its own INI. One process per variant, private inert image.
#include "loader082.inc"
namespace project83 {
static void image(const wchar_t* game){
    assert(support());setvbuf(stdout,nullptr,_IONBF,0);process=GetCurrentProcess();
    assert(loadImage((u8*)LoadLibraryExW(game,nullptr,DONT_RESOLVE_DLL_REFERENCES)));
    DWORD old,tmp;assert(VirtualProtect(base+0x1755000,0x2000,PAGE_READWRITE,&old));
    checks::imports();assert(VirtualProtect(base+0x1755000,0x2000,old,&tmp));
    attachVisibility(game);
}
static u64 plugin(const wchar_t* file){
    auto lib=LoadLibraryW(file);assert(lib);
    auto fn=reinterpret_cast<bool(*)(PluginInfo*)>((ptr)GetProcAddress(lib,"EML6_Load"));
    PluginInfo info{};assert(fn&&fn(&info)&&fn(&info)&&(info.pluginVersion==0x900090000ULL||info.pluginVersion==0x800020000ULL));
    return info.pluginVersion;
}
static void pin(){
    DWORD_PTR s=0,m=0;
    if(GetProcessAffinityMask(GetCurrentProcess(),&s,&m)&&s)
        assert(SetThreadAffinityMask(GetCurrentThread(),s&0x80?0x80:s&(0-s)));
}
}
