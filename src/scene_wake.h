#pragma once
// The attached EDF System and animation queues use a manual-reset completion
// event per worker. After a join every completion remains signaled until the
// next publisher resets it. Do not clear the event of an unneeded sleeper.
namespace wake {
using crowd::Job;
static bool valid(){
    return crowd::sig(0x65f80,290,0x379e13e8)&&crowd::sig(0x65b90,465,0xdc50c921);
}
static std::atomic<bool> witness[2]{};
#ifdef FIXTURE
static thread_local int saved;
#endif
static void dispatch(u8* pool,Job job,ptr records,int n){
    auto normal=ranges::dispatch;
    const bool animation=job==Job(base+ranges::anim);
    if((!animation&&job!=Job(base+ranges::scene))||!pool||n<0||n>4096||(!records&&n))
        return normal(pool,job,records,n);
    u64 threads=get<u64>(pool,24);
    auto entries=get<u8*>(pool,8);
    if(threads<3||threads>64||n>(threads>=12?512:32)||
       !entries||get<ptr>(pool,32)||get<int>(pool,40)||get<ptr>(pool,48))
        return normal(pool,job,records,n);
    auto p=animation?ranges::plan<ranges::anim>(n,int(threads)):ranges::plan<ranges::scene>(n,int(threads));
    HANDLE done[64],start[64];
    for(unsigned i=0;i<threads;i++){
        auto w=get<u8*>(entries,i*16+8);
        if(!w||get<ptr>(w,24)!=pool+32||w[56]!=1||get<ptr>(w,64))return normal(pool,job,records,n);
        done[i]=get<HANDLE>(w,48);start[i]=get<HANDLE>(w,40);
        if(!done[i]||!start[i])return normal(pool,job,records,n);
    }
    // This check is nonblocking. The verified constructor makes each done
    // event manual-reset. A busy or initializing pool stays entirely stock.
    if(WaitForMultipleObjects(DWORD(threads),done,TRUE,0)!=WAIT_OBJECT_0||
       crowd::engaged.test_and_set(std::memory_order_acquire))
        return normal(pool,job,records,n);
    auto cursor=reinterpret_cast<volatile LONG*>(pool+44);
    memcpy(pool+48,&p.fn,sizeof p.fn);
    memcpy(pool+32,&records,sizeof records);
    memcpy(pool+40,&p.units,sizeof p.units);
    __atomic_store_n(cursor,0,__ATOMIC_RELEASE);
    int active=0;
    for(;active<int(threads);++active){
        // Never interpret a claimed unit as finished. The unchanged native
        // join still waits for every worker that received a start event.
        if(__atomic_load_n(cursor,__ATOMIC_ACQUIRE)>=p.units)break;
        if(!ResetEvent(done[active]))break;
        if(!SetEvent(start[active])){
            SetEvent(done[active]);
            break;
        }
    }
    if(!active&&n){
        // No callback was signaled. Hand the complete request back intact.
        crowd::engaged.clear(std::memory_order_release);
        return normal(pool,job,records,n);
    }
    if(n>=64)crowd::help(pool,p.fn,records,p.units);
    crowd::engaged.clear(std::memory_order_release);
#ifdef FIXTURE
    saved=int(threads)-active;
#endif
    if(logging){
        if(p.fn!=job)usage::once(animation?usage::animation:usage::scene,u32(n));
        auto& seen=witness[animation];
        if(n&&active<int(threads)&&!seen.load(std::memory_order_relaxed)&&!seen.exchange(true))
            logline(animation?"USED SceneWake animation omitted=":"USED SceneWake scene omitted=",u32(threads)-active,true);
    }
}
}
