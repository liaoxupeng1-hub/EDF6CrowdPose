#pragma once
// Ordinary route-0 deep lists only. Attribute completed pass calls to the
// final number of draws from this list. No retained game pointers.
namespace material91 {
static bool enabled=false;
struct Meter {
    u64 count[7],time[7];
};
struct Group {
    u64 lists,draws,states,ticks;
    Meter detail;
};
static thread_local Group rows[3][2][3][2]{};
static thread_local Meter* current=nullptr;
static thread_local u32 seed=0;
struct Scope {
    Meter values{};
    Meter* saved;
    bool watch,inspect=false;
    explicit Scope(unsigned source,unsigned bone,u32 mode,bool main):saved(current),
        watch(enabled&&main&&mode==1&&((source==5&&bone==2)||((source==3||source==4)&&bone>=1&&bone<=2))){
        if(watch){
            if(!seed)seed=GetCurrentThreadId()|1u;
            seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;
            inspect=(seed&1u)!=0;
        }
        current=inspect?&values:nullptr;
    }
    ~Scope(){current=saved;}
    void finish(unsigned source,unsigned bone,u64 draws,u64 states,u64 ticks)const{
        if(!watch)return;
        auto& g=rows[source-3][bone-1][draws>1?2:unsigned(draws)][inspect];
        ++g.lists;g.draws+=draws;g.states+=states;g.ticks+=ticks;
        if(inspect)for(unsigned i=0;i<7;++i){
            g.detail.count[i]+=values.count[i];g.detail.time[i]+=values.time[i];
        }
    }
};
// Read the count only. Validate every sampled pass separately, including
// those reached after an earlier callback. Never read commands or walk
// resources when this entry is owned by a third party.
static __attribute__((noinline)) unsigned bin(const u8* mat,u64 key,u64 pass){
    const DWORD err=GetLastError();
    struct Restore {DWORD e;~Restore(){SetLastError(e);}} restore{err};
    if(!crowd::sig(0x1151330,125,0x30d1530eu)||key>65535||pass>65535)return 6;
    auto word=[](uintptr_t a,uintptr_t offset,u64& dst){
        return a>=65536&&(a&7)==0&&a<=0x7ffffffefff8ULL-offset&&read((ptr)(a+offset),&dst,8);
    };
    u64 owner,program,table,count;
    if(!word(uintptr_t(mat),0x110,owner)||!word(owner,8,program)||
       !word(program,key*32+8,table)||!word(table,pass*32+24,count)||count>65535)return 6;
    return !count?0:count<=4?1:count<=8?2:count<=16?3:count<=32?4:5;
}
static void output(ProbeLog& log,u64 up,u64 hz){
    char text[736];auto tid=GetCurrentThreadId();
    for(unsigned s=0;s<3;s++)for(unsigned b=0;b<2;b++)for(unsigned d=0;d<3;d++)for(unsigned a=0;a<2;a++){
        auto& r=rows[s][b][d][a];if(!r.lists)continue;
        const auto* c=r.detail.count;const auto* t=r.detail.time;
        snprintf(text,sizeof text,"MATERIAL_PASS tid=%lu up=%llu hz=%llu source=%u bone=%u bucket=%u arm=%u n=%llu draws=%llu states=%llu apply_ticks=%llu c0=%llu c1=%llu c2=%llu c3=%llu c4=%llu c5=%llu unknown=%llu t0=%llu t1=%llu t2=%llu t3=%llu t4=%llu t5=%llu unknown_ticks=%llu",
          tid,up,hz,s+3,b+1,d,a,r.lists,r.draws,r.states,r.ticks,c[0],c[1],c[2],c[3],c[4],c[5],c[6],t[0],t[1],t[2],t[3],t[4],t[5],t[6]);
        log.line(text);r={};
    }
}
}
