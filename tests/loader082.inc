// Mirror the three resolved native imports inside the inert private image.
#include <string>
#include <cassert>
static void attachVisibility(const wchar_t* game){
    std::wstring path(game);auto n=path.find_last_of(L"\\/");
    assert(n!=std::wstring::npos);
    path.resize(n+1);path+=L"umbra_sandlot.dll";
    auto mod=(u8*)LoadLibraryExW(path.c_str(),nullptr,DONT_RESOLVE_DLL_REFERENCES);
    assert(mod);
    struct Import {u32 r,n,h;};
    for(const auto& p : {Import{0x1756868,0x2cf60,0},Import{0x1756870,0x2cca0,0},Import{0x1756888,0x2fd70,0}}){
        auto dst=base+p.r;DWORD prior,discard;
        assert(VirtualProtect(dst,8,PAGE_READWRITE,&prior));
        auto q=mod+p.n;memcpy(dst,&q,8);
        assert(VirtualProtect(dst,8,prior,&discard));
    }

}
