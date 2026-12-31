#pragma once
// Inside targets. The nearest selector belongs to the game or to the exact
// reviewed helicopter plug-in. Never write that slot or copy its private rank.
// Resolve only outside the registry lock. Keep one verified module reference.
namespace bridge88 {
constexpr u32 slot=0x17c2950,stock=0x54a3b0,entry=0x47f0;
static bool enabled=false;
static std::atomic<u8*> owner{};
static std::atomic_flag checking=ATOMIC_FLAG_INIT;
static std::atomic<uintptr_t> rejectedAddress{};
static inline bool expected(const u8* h){
    return get<u64>(h,entry)==0x4853565756415741ULL&&
           get<u64>(h,0x4390)==0x84894480c4834853ULL&&
           get<ptr>(h,0x1a8a90)==base&&
           get<u32>(h,0xebf00)==0x17db238&&get<u32>(h,0xebf28)==0x17def98&&
           get<u32>(h,0xebf50)==0x17df338;
}
static bool sha256(const u8* data,DWORD n,const char* text){
    HCRYPTPROV provider=0;
    if(!CryptAcquireContextW(&provider,nullptr,nullptr,PROV_RSA_AES,CRYPT_VERIFYCONTEXT|CRYPT_SILENT))return false;
    HCRYPTHASH hash=0;BYTE bytes[32];DWORD size=sizeof bytes;
    const bool ok=CryptCreateHash(provider,CALG_SHA_256,0,0,&hash)&&CryptHashData(hash,data,n,0)&&
        CryptGetHashParam(hash,HP_HASHVAL,bytes,&size,0)&&size==sizeof bytes;
    if(hash)CryptDestroyHash(hash);
    CryptReleaseContext(provider,0);
    if(!ok)return false;
    const char* digits="0123456789abcdef";
    for(unsigned i=0;i<size;i++)if(digits[bytes[i]>>4]!=text[i*2]||digits[bytes[i]&15]!=text[i*2+1])return false;
    return true;
}
static bool recognized(HMODULE module){
    auto h=(u8*)module;
    u8 dos[64],nt[84];
    if(!read(h,dos,sizeof dos)||get<u16>(dos,0)!=0x5a4d)return false;
    const auto off=get<u32>(dos,60);
    if(off>0x1000||!read(h+off,nt,sizeof nt)||get<u32>(nt,0)!=0x4550||
        get<u16>(nt,4)!=0x8664||get<u32>(nt,8)||get<u16>(nt,24)!=0x20b||get<u32>(nt,80)!=0x1e8000||
        (ptr)GetProcAddress(module,"EDF6HU_GetRuntime")!=h+0x1d660||
        (ptr)GetProcAddress(module,"EML6_Load")!=h+0x1d6d0)return false;
    constexpr DWORD fileSize=1623705,codeSize=0x55100;
    wchar_t path[2048];DWORD n=GetModuleFileNameW(module,path,2048);
    if(!n||n>=2048)return false;
    auto file=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,FILE_FLAG_SEQUENTIAL_SCAN,nullptr);
    if(file==INVALID_HANDLE_VALUE)return false;
    LARGE_INTEGER size{};
    const bool good=GetFileSizeEx(file,&size)&&size.QuadPart==fileSize;
    auto mem=good?(u8*)VirtualAlloc(nullptr,fileSize,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE):nullptr;
    DWORD got=0;
    bool ok=mem&&ReadFile(file,mem,fileSize,&got,nullptr)&&got==fileSize;
    CloseHandle(file);
    // Neither filenames nor exports alone are evidence of this build. The
    // reviewed .text range contains no relocations and must also match live.
    ok=ok&&sha256(mem,fileSize,"32c59da3c6d95e52af71ad632b871889c610a29e5e8c75d12f0a9b389393ec67")&&
       read(h+0x1000,mem,codeSize)&&sha256(mem,codeSize,"d8398c9a2210cb8989f8bfae467f0e7c511bdabbc62ff1b4b9c97eaa46bd4693")&&expected(h);
    if(mem)VirtualFree(mem,0,MEM_RELEASE);
    return ok;
}
static __attribute__((noinline,cold)) bool discover(ptr fn){
    if(!fn||rejectedAddress.load(std::memory_order_relaxed)==uintptr_t(fn)||
       checking.test_and_set(std::memory_order_acquire))return false;
    const auto last=GetLastError();const unsigned csr=_mm_getcsr();
    struct Restore {DWORD err;unsigned mx;~Restore(){
        checking.clear(std::memory_order_release);_mm_setcsr(mx);SetLastError(err);
    }} restore{last,csr};
    if(auto h=owner.load(std::memory_order_acquire))return h+entry==fn&&expected(h);
    HMODULE module=nullptr;MEMORY_BASIC_INFORMATION m{};
    if(VirtualQuery(fn,&m,sizeof m)&&m.State==MEM_COMMIT&&m.Type==MEM_IMAGE&&
       (m.Protect==PAGE_EXECUTE_READ||m.Protect==PAGE_EXECUTE_WRITECOPY)&&
       uintptr_t(fn)-uintptr_t(m.AllocationBase)==entry&&
       GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,(LPCWSTR)fn,&module)){
        if(module==m.AllocationBase&&recognized(module)&&get<ptr>(base,slot)==fn){
            owner.store((u8*)module,std::memory_order_release);
            logline("BOUND TargetHeliBridge 0.2.10");
            return true;
        }
        FreeLibrary(module);
    }
    rejectedAddress.store(uintptr_t(fn),std::memory_order_relaxed);
    return false;
}
static inline bool accept(ptr fn,bool resolve){
    if(fn==base+stock)return true;
    if(!enabled)return false;
    auto h=owner.load(std::memory_order_acquire);
    return h?h+entry==fn&&expected(h):resolve&&discover(fn);
}
static inline bool heli(const u8* obj){
    auto v=get<uintptr_t>(obj,0)-uintptr_t(base);
    return v==0x17db238||v==0x17def98||v==0x17df338;
}
}
