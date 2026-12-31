#pragma once
namespace sync97 {
using Timer=u8*(*)(u8*);
using Reset=int(*)(u8*,u8);
using Probe=u8(*)(u8*);
using Clean=u64(*)(u8*);
static u8* timer(u8* value){
    auto r=Timer(base+0x66ca0)(value);
    Preserve env;
    if(auto p=current){
        if(p->identity||r!=value)p->invalid=true;
        else{
            p->identity=uintptr_t(value);
            p->start=get<u64>(value,0);
        }
    }else step99::signalBegin(value,r);
    return r;
}
static int done(u8* ev,u8 set){
    {
        Preserve env;
        if(auto p=current){
            if(p->identity!=uintptr_t(ev)+8||p->stop||set)p->invalid=true;
            else p->stop=clock();
        }else step99::signalEnd(ev,set);
    }
    return Reset(base+0x50dd0)(ev,set);
}
static u64 retire(u8* list){
    const auto raw=Clean(base+0x111bbb0);
    auto p=current;
    if(!p){
        if(!step99::sig.active)return raw(list);
        step99::cleanBegin();
        const auto answer=raw(list);
        step99::cleanEnd();
        return answer;
    }
    const auto t=startClock();const auto result=raw(list);
    Preserve env;
    if(p->clean||!p->stop)p->invalid=true;
    else {p->release=clock()-t;p->clean=true;}
    return result;
}
static u8 retryEvent(u8* ev){
    auto p=current;
    const auto stock=Probe(base+0x50e00);
    if(!p||p->invalid||!p->start||p->stop||p->identity!=uintptr_t(ev)+8)return stock(ev);
    ++p->checks;
    // Short waits: no new clock read on 127 of 128 retries. Never borrow a
    // handle across a call. Once signalled, do not consume it a second time.
    if(!p->late&&(p->checks&127))return stock(ev);
    const auto t=startClock();
    p->late=t>=p->start&&(t-p->start)>=threshold&&(t-p->start)<ceiling;
    if(!p->late)return stock(ev);
    const auto event=get<HANDLE>(ev,0);
    if(!event||event==INVALID_HANDLE_VALUE)return stock(ev);
    ++p->timed;
    const auto result=WaitForSingleObject(event,2);
    if(result==WAIT_OBJECT_0){++p->success;return 1;}
    if(result==WAIT_TIMEOUT)++p->expired;
    else {++p->errors;p->late=false;p->invalid=true;}
    return 0;
}
static u64 standalone(u8* renderer){
    Ticket t{};Scope scope(&t);
    return Fence(base+fenceTarget)(renderer);
}
static bool valid(){
    return (enabled||crowd::sig(0x11a3040,43,0x34189983))&&crowd::sig(fenceTarget,399,0xeb6ad48a)
        &&crowd::sig(0x1118a80,62,0x2dd4d8dc)&&crowd::sig(0x66ca0,24,0xafc9d6a8)
        &&crowd::sig(0x66d00,96,0x6e9a7a4f)&&crowd::sig(0x50d10,95,0xebec5ca9)
        &&crowd::sig(0x50e00,25,0x01aed0e3)&&crowd::sig(0x50dd0,21,0x727b79e9)
        &&crowd::sig(0x111bbb0,233,0xf8fd3464)
        &&(!park||(imageRange(0x17556f8,8)&&get<ptr>(base,0x17556f8)==(ptr)&WaitForSingleObject));
}
static bool install(bool probe,bool wait){
    LARGE_INTEGER hz{};
    if((probe&&(!logging||!enabled))||(!probe&&!wait)||!QueryPerformanceFrequency(&hz)||hz.QuadPart<1000)return false;
    threshold=u64(hz.QuadPart)/250;ceiling=u64(hz.QuadPart)/2;
    park=wait;
    if(!valid()){park=false;return false;}
    Edit group[5]{};int n=0;
    if(!enabled)group[n++]={fenceSite,5,(ptr)standalone};
    group[n++]={timerCall,5,(ptr)timer};
    if(probe){
        group[n++]={resetCall,5,(ptr)done};
        group[n++]={cleanupCall,5,(ptr)retire};
    }
    if(wait)group[n++]={retryCall,5,(ptr)retryEvent};
    if(!commitEdits(group,n,valid)){park=false;return false;}
    timing=probe;active=true;return true;
}
}
