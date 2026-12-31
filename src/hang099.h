#pragma once
// Combat only. Producers publish integers at pre-existing boundaries. One aligned
// word per lane, no locks, heap, game pointers or file IO on either hot path.
namespace watch99 {
enum Phase:unsigned { outside,poll,report,system,record,lead,system20,objects20,dispatch,system38,
                      state,signal,release,bullet,animation,pre,objects,post,fence,blast,pace,count };
constexpr const char* names[]={"outside","poll","report","system","record","lead","system20",
   "objects20","dispatch","system38","state","state_signal","state_cleanup","bullet",
   "animation","physics_pre","objects","physics_post","fence","bomb","pace"};
static_assert(sizeof(names)/sizeof(*names)==count && count<=32);
static_assert(std::atomic<u64>::is_always_lock_free && std::atomic<u32>::is_always_lock_free);
struct alignas(64) Lane {std::atomic<u64> word{0};};
static Lane mainLane,viewLane;
static std::atomic<u32> owner{0};
static std::atomic<bool> enabled{false};
static wchar_t file[1056];
static u32 limit=3000;
struct Cursor {
    u32 frame,serial,step,level;
    Phase stage;
    bool mine;
};
static thread_local Cursor self{};
static inline u64 pack(const Cursor& s){
    return (u64(s.frame)<<32)|(u64(s.serial&4095)<<20)|(u64(s.level<4095?s.level:4095)<<8)|
           (u64(s.step<7?s.step:7)<<5)|unsigned(s.stage);
}
static inline void publish(Phase stage,u32 level=0){
    if(!self.mine)return;
    self.stage=stage;self.level=level;++self.serial;
    mainLane.word.store(pack(self),std::memory_order_release);
}
static inline void next(){
    if(!enabled.load(std::memory_order_relaxed)){self.mine=false;return;}
    if(!self.mine){
        const DWORD id=GetCurrentThreadId();
        DWORD free=0;
        if(!owner.compare_exchange_strong(free,id)&&free!=id)return;
        self.mine=true;
    }
    ++self.frame;self.step=0;publish(poll);
}
static inline void advance(unsigned n,Phase stage){
    if(self.mine){self.step=n;publish(stage);}
}
struct Scope {
    Phase old;
    unsigned depth;
    explicit Scope(Phase stage,unsigned level=0):old(self.stage),depth(self.level){publish(stage,level);}
    ~Scope(){publish(old,depth);}
};
static inline void view(bool entering){
    if(!enabled.load(std::memory_order_relaxed))return;
    static thread_local u32 completed=0;
    if(!entering)++completed;
    viewLane.word.store((u64(GetCurrentThreadId())<<32)|u32((completed<<1)|entering),std::memory_order_release);
}
// CPU observations are made by this thread only. A missing handle is missing
// evidence. The observed thread is never suspended, signaled or sampled for data.
struct Cpu {
    DWORD tid=0;
    HANDLE handle=nullptr;
    u64 stamp=0,begin=0;
    bool ok=false,ready=false;
    void readTime(DWORD id,bool reset){
        if(id!=tid){
            if(handle)CloseHandle(handle);
            tid=id;ready=false;
            handle=id?OpenThread(THREAD_QUERY_LIMITED_INFORMATION,FALSE,id):nullptr;
        }
        FILETIME a,b,k,u;
        ok=handle&&GetThreadTimes(handle,&a,&b,&k,&u);
        if(!ok){ready=false;return;}
        stamp=((u64(k.dwHighDateTime)<<32)|k.dwLowDateTime)+((u64(u.dwHighDateTime)<<32)|u.dwLowDateTime);
        if(reset){begin=stamp;ready=true;}
    }
    i64 delta()const{return ok&&ready&&stamp>=begin?i64((stamp-begin)/10):-1;}
};
static bool append(const char* text,int n){
    if(n<=0||n>=1024)return false;
    HANDLE h=CreateFileW(file,FILE_APPEND_DATA,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
                         nullptr,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(h==INVALID_HANDLE_VALUE)return false;
    DWORD w=0;
    const bool ok=WriteFile(h,text,DWORD(n),&w,nullptr)&&w==DWORD(n);
    CloseHandle(h);
    return ok;
}
struct Tracker {
    u64 first=0,prior=0,due=0,last=0,oldView=0;
    u32 loops=0;
    bool watching=false,alerted=false;
    Cpu cpu,render;
    bool check(u64 now,u64 main,u64 vis,DWORD id){
        if(!id||!main){prior=now;return true;}
        const DWORD frame=DWORD(main>>32);
        const bool moved=!watching||frame!=loops;
        const u64 gap=now-prior;
        const bool emit=moved?alerted:now>=due;
        cpu.readTime(id,moved&&!alerted);
        render.readTime(DWORD(vis>>32),moved&&!alerted);
        if(emit){
            char b[1024];
            const int n=snprintf(b,sizeof b,
                "WATCH_%s pid=%lu up=%llu since_ms=%llu poll_ms=%llu tid=%lu frame=%lu step=%u stage=%s depth=%u "
                "serial=%u changed=%d cpu_us=%lld view_tid=%lu views=%lu view_inside=%u view_changed=%d view_cpu_us=%lld\r\n",
                moved?"RESUME":alerted?"STILL":"STALL",GetCurrentProcessId(),now,now-first,gap,id,frame,
                unsigned((main>>5)&7),names[main&31],unsigned((main>>8)&4095),unsigned((main>>20)&4095),
                int(main!=last),cpu.delta(),DWORD(vis>>32),DWORD(vis)>>1,unsigned(vis&1),int(vis!=oldView),render.delta());
            if(!append(b,n))return false;
            due=now+(alerted?15000:5000);
            alerted=true;
        }
        if(moved){
            if(alerted){cpu.readTime(id,true);render.readTime(DWORD(vis>>32),true);}
            loops=frame;first=now;due=now+limit;watching=true;alerted=false;
        }
        last=main;oldView=vis;prior=now;return true;
    }
};
static DWORD WINAPI monitor(void* module){
    char line[1024];
    const int n=snprintf(line,sizeof line,"WATCH_START version=0.9.9 pid=%lu up=%llu threshold_ms=%lu poll_ms=250\r\n",
                         GetCurrentProcessId(),GetTickCount64(),limit);
    Tracker t;
    if(append(line,n)){
        while(enabled.load(std::memory_order_acquire)){
            Sleep(250);
            if(!t.check(GetTickCount64(),mainLane.word.load(std::memory_order_acquire),
                        viewLane.word.load(std::memory_order_acquire),owner.load(std::memory_order_acquire)))break;
        }
    }
    enabled.store(false,std::memory_order_release);
    if(t.cpu.handle)CloseHandle(t.cpu.handle);
    if(t.render.handle)CloseHandle(t.render.handle);
    // Lifetime is the game process. On diagnostic I/O failure release only
    // the monitor's own module reference. No DllMain waits or teardown locks.
    FreeLibraryAndExitThread(HMODULE(module),0);
}
static bool start(u32 ms){
    if(!logging||enabled.load()||wcslen(iniPath)<5||wcslen(iniPath)>=1024)return false;
    wcscpy(file,iniPath);wcscpy(file+wcslen(file)-4,L".hang.log");
    limit=ms>=1000&&ms<=60000?ms:3000;
    HMODULE module{};
    if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,(LPCWSTR)&monitor,&module))return false;
    enabled.store(true,std::memory_order_release);
    HANDLE worker=CreateThread(nullptr,0,monitor,module,0,nullptr);
    if(!worker){enabled.store(false);FreeLibrary(module);return false;}
    CloseHandle(worker);return true;
}
}
