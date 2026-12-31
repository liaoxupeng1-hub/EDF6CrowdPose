#pragma once
// Only nested in an already sampled Basic +28 / 496B61. No extra traversal
// or per-item clock. A tail starts at the first 481F40 call and stops at
// the entry of 482400. It excludes the first record's initial preparation.
namespace head85 {
using Validate=u8(*)(u8*,u8,u8*);
struct Sample {
    u64 first=0,items=0,bones=0,boneTicks=0,tail=0,post=0;
    uintptr_t head;
    bool inside=false,finished=false;
    unsigned bin;
};
struct Bin {
    u64 n,ticks,bones,boneTicks,lists,items,tail,states,post,incomplete;
};
static thread_local Bin totals[3]{};
static thread_local Sample* current=nullptr;
static bool enabled=false;
static inline Sample* open(){
    auto t=active();
    if(!t||t->level!=head+1||t->inActor||!current||current->inside||current->finished)return nullptr;
    return current;
}
static void propagate(u8* sk,u8* item){
    const auto fn=Action(base+0x1100bd0);
    auto s=open();
    if(!s||s->first)return fn(sk,item);
    s->inside=true;
    const auto a=ant::clockTicks();fn(sk,item);const auto b=ant::clockTicks();
    ++s->bones;s->boneTicks+=b-a;s->inside=false;
}
static u8 itemCheck(u8* self,u8 value,u8* pair){
    const auto fn=Validate(base+0x481f40);
    auto s=open();
    if(!s||s->head!=uintptr_t(self))return fn(self,value,pair);
    ++s->items;
    if(!s->first)s->first=ant::clockTicks();
    return fn(self,value,pair);
}
static void finalState(u8* self){
    auto fn=Sync(base+0x482400);
    auto s=open();
    if(!s||s->head!=uintptr_t(self))return fn(self);
    s->finished=true;
    const auto a=ant::clockTicks();fn(self);const auto b=ant::clockTicks();
    if(s->first)s->tail=a-s->first;
    s->post=b-a;
}
static void sample(Ticket& t,Action fn,u8* self,u8* tick,u64 rows){
    Sample s{};
    s.head=uintptr_t(self);s.bin=rows==1?1:rows==2?2:0;
    struct Restore {Sample* prior;~Restore(){current=prior;}} restore{current};
    current=&s;
    auto& part=m.part[head];const auto before=part.ticks;
    timed<head>(t,[&]{fn(self,tick);});
    auto& bin=totals[s.bin];++bin.n;bin.ticks+=part.ticks-before;
    bin.bones+=s.bones;bin.boneTicks+=s.boneTicks;bin.items+=s.items;
    bin.lists+=s.finished&&s.items!=0;bin.tail+=s.tail;bin.states+=s.finished;bin.post+=s.post;
    bin.incomplete+=s.items&&!s.finished;
}
static bool valid(){
    return crowd::sig(0x483f13,60,0xb999ce11)&&crowd::sig(0x4840cc,57,0xd8140b64)&&
        crowd::sig(0x4842ab,45,0xa3a45971)&&crowd::sig(0x1100bd0,15,0xa4e4397e)&&
        crowd::sig(0x481f40,392,0x5cc7ae53)&&crowd::sig(0x482400,489,0x68cbf2d5);
}
static bool install(){
    if(!valid())return false;
    Edit e[]={{0x483f3d,5,(ptr)propagate},{0x4840ed,5,(ptr)itemCheck},{0x4842c6,5,(ptr)finalState}};
    return enabled=commitEdits(e,3,valid);
}
static void output(ProbeLog& log,u64 up,u64 span,u64 hz){
    if(!enabled)return;
    char line[480];
    for(int i=0;i<3;i++){
        auto& v=totals[i];if(!v.n)continue;
        snprintf(line,sizeof line,"HEAD_STAGE tid=%lu up=%llu span=%llu hz=%llu bin=%d n=%llu ticks=%llu bones=%llu bone_ticks=%llu lists=%llu items=%llu tail_ticks=%llu states=%llu state_ticks=%llu incomplete=%llu",
             GetCurrentThreadId(),up,span,hz,i,v.n,v.ticks,v.bones,v.boneTicks,v.lists,v.items,v.tail,v.states,v.post,v.incomplete);
        log.line(line);v={};
    }
}
}
