// Reused loader primitives from local 0.1.2. No Havok hooks.
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <windows.h>
using u8 = unsigned char;
using u16 = unsigned short;
using u32 = DWORD;
using u64 = uint64_t;
using i64 = int64_t;
using usize = SIZE_T;
using ptr = void *;
using wch = wchar_t;
static_assert(sizeof(void *) == 8);
static u8 *base;
static ptr process;
static u32 imageSize;
static bool installed;
static wch iniPath[1024], logPath[1024];
static bool logging = false;
// One scoped append handle per diagnostic report, including when a render
// histogram spans multiple blocks. No handle survives the report.
struct ProbeLog {
    char block[2048];
    DWORD used=0;
    HANDLE file=INVALID_HANDLE_VALUE;
    ProbeLog()=default;
    ProbeLog(const ProbeLog&)=delete;
    ProbeLog& operator=(const ProbeLog&)=delete;
    void close(){
        if(file!=INVALID_HANDLE_VALUE){CloseHandle(file);file=INVALID_HANDLE_VALUE;}
    }
    void flush(){
        if(!used)return;
        if(file==INVALID_HANDLE_VALUE)
            file=CreateFileW(logPath,FILE_APPEND_DATA,FILE_SHARE_READ|FILE_SHARE_WRITE,
                             nullptr,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(file!=INVALID_HANDLE_VALUE){
            DWORD written=0;
            if(!WriteFile(file,block,used,&written,nullptr)||written!=used)close();
        }
        used=0;
    }
    void line(const char* text){
        if(!logging)return;
        size_t n=strlen(text);
        if(n+2>sizeof block)return;
        if(n+2+used>sizeof block)flush();
        memcpy(block+used,text,n);
        used+=DWORD(n);
        block[used++]='\r';block[used++]='\n';
    }
    ~ProbeLog(){flush();close();}
};
static void logline(const char *s, u32 n = 0, bool number = false)
{
    if (!logging) return;
    char b[240];
    u32 k = 0;
    while (*s && k < 210)
        b[k++] = *s++;
    if (number)
    {
        char digits[10];
        u32 j = 0;
        do
        {
            digits[j++] = (char)('0' + n % 10);
            n /= 10;
        } while (n);
        while (j)
            b[k++] = digits[--j];
    }
    b[k++] = '\r';
    b[k++] = '\n';
    ptr f = CreateFileW(logPath, 4, 3, nullptr, 4, 0x80, nullptr);
    if (f != (ptr)(u64)-1)
    {
        u32 written;
        WriteFile(f, b, k, &written, nullptr);
        CloseHandle(f);
    }
}
static bool read(const void *p, void *out, usize n)
{
    usize got = 0;
    return p && ReadProcessMemory(process, p, out, n, &got) && got == n;
}
template <typename T> static T get(const u8 *b, u32 off)
{
    T t;
    memcpy(&t, b + off, sizeof(T));
    return t;
}
static bool imageRange(u32 off, u32 n)
{
    return off < imageSize && n <= imageSize - off;
}
static bool equal(const void *p, const u8 *bytes, u32 n)
{
    u8 b[80];
    if (n > sizeof(b) || !read(p, b, n))
        return false;
    for (u32 i = 0; i < n; i++)
        if (b[i] != bytes[i])
            return false;
    return true;
}
static bool match(u32 off, const u8 *bytes, u32 n)
{
    return imageRange(off, n) && equal(base + off, bytes, n);
}
static bool loadImage(u8 *module)
{
    base = module;
    if (!base)
        return false;
    u8 dos[64], nt[84];
    if (!read(base, dos, sizeof(dos)) || get<u16>(dos, 0) != 0x5A4D)
        return false;
    u32 e = get<u32>(dos, 60);
    if (e < 64 || e > 0x100000 || !read(base + e, nt, sizeof(nt)))
        return false;
    if (get<u32>(nt, 0) != 0x4550 || get<u16>(nt, 4) != 0x8664 || get<u16>(nt, 24) != 0x20B)
        return false;
    imageSize = get<u32>(nt, 80);
    return imageSize == 0x22ce000 && get<u32>(nt, 8) == 0x678ccb46;
}
static bool relcall(u8 *site, u8 *dest, u8 *out)
{
    i64 d = (i64)(u64)dest - (i64)(u64)(site + 5);
    if (d < -2147483648LL || d > 2147483647LL)
        return false;
    out[0] = 0xE8;
    u32 v = (u32)d;
    for (u32 i = 0; i < 4; i++)
        out[i + 1] = (u8)(v >> (8 * i));
    return true;
}
static void jump(u8 *p, void *dest)
{ // RIP-indirect absolute jump; no register clobber.
    p[0] = 0xFF;
    p[1] = 0x25;
    for (int i = 2; i < 6; i++)
        p[i] = 0;
    u64 v = (u64)dest;
    for (int i = 0; i < 8; i++)
        p[6 + i] = (u8)(v >> (i * 8));
}
static u8 *allocateNear()
{
    u64 start = ((u64)base + imageSize + 0xffffULL) & ~0xffffULL;
    // Try 512 MiB immediately above EDF.dll, always well within rel32 reach.
    for (u64 d = 0; d < 0x20000000ULL; d += 0x10000ULL)
    {
        u8 *p = (u8 *)VirtualAlloc((ptr)(start + d), 4096, 0x3000, 0x04);
        if (p)
            return p;
    }
    return nullptr;
}
struct PluginInfo
{
    u32 version;
    const char *name;
    u64 pluginVersion;
};
static_assert(sizeof(PluginInfo) == 24);
static bool paths()
{
    HMODULE me{};
    if (!GetModuleHandleExW(6, (LPCWSTR)&paths, &me))
        return false;
    DWORD n = GetModuleFileNameW(me, iniPath, 1024);
    if (n < 5 || n >= 1024)
        return false;
    wcscpy(iniPath + n - 4, L".ini");
    wcscpy(logPath, iniPath);
    wcscpy(logPath + n - 4, L".log");
    return true;
}
