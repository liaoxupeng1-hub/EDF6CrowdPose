#pragma once
// Called only inside the original registry lock. Multiple hostile teams share
// the same best score. No persistent roster, object pointer or actor state.
namespace team90 {
struct Side {u8* head;u32 size;};
// Fused in-order read and score. All output is private until the entire walk
// including the last side has passed validation. No native visitor is called
// here. If a partner is needed we discard the scratch result and return the
// entire request to the unchanged game finder, with no duplicated callbacks.
static inline Route visitSide(const Side& s,u8* scratch,bool cooperate){
    auto head=s.head;
    u8* stack[64];
    auto node=get<u8*>(head,8),parent=head;
    unsigned depth=0,seen=0;
    auto first=get<u8*>(head,0);
    if(!first||first==head)return tree;
    while(node!=head||depth){
        while(node!=head){
            if(!node||depth>=64||seen>=s.size||node[25]||get<u8*>(node,8)!=parent)return tree;
            ++seen;stack[depth++]=node;parent=node;node=get<u8*>(node,0);
        }
        auto item=stack[--depth];
        if(first&&first!=item)return tree;
        first=nullptr;
        auto obj=get<u8*>(item,32);
        if(!obj)return tree;
        if(!obj[0x2e8]&&!(obj[0x380]&0x80)){
            if(cooperate&&bridge88::heli(obj))return partner;
            score87::consider(scratch,obj);
        }
        parent=item;node=get<u8*>(item,16);
    }
    return seen==s.size&&parent==get<u8*>(head,16)?completed:tree;
}
static __attribute__((noinline)) Route score(const Side* sides,unsigned count,u8* task,u8* self,int team,ptr cb){
    const auto csr=_mm_getcsr();
    if((csr&0x1f80)!=0x1f80)return policy;
    if(get<ptr>(task,0)!=base+0x17c2948||get<ptr>(task,40)!=self||
       get<ptr>(self,0x548)||get<int>(self,0x314)!=team||!score87::live(cb))return changed;
    alignas(16)u8 local[64];
    memcpy(local+16,task+16,20);
    memcpy(local+48,task+48,9);
    for(unsigned i=0;i<count;++i){
        const Route r=visitSide(sides[i],local,cb!=base+bridge88::stock);
        if(r!=completed){_mm_setcsr(csr);return r;}
    }
    if(get<ptr>(self,0x548)||get<int>(self,0x314)!=team||get<ptr>(task,40)!=self||
       get<ptr>(task,0)!=base+0x17c2948||get<ptr>(base,bridge88::slot)!=cb){
        _mm_setcsr(csr);return changed;
    }
    memcpy(task+32,local+32,4);memcpy(task+48,local+48,8);
    return completed;
}
template<bool Watch>
static __attribute__((noinline)) void run(u8* rows,int* relation,unsigned count,int team,
    u8* first,u32 length,unsigned side,unsigned second,u8* task,u8* self,ptr cb,score87::Observation& q){
    auto& info=q.teams;
    // Assignment is independent of the contents of any team or candidate.
    const bool control=Watch&&q.timed&&!(score87::state.rng&32u);
    info.route=control?prior:limit;
    if(side==unsigned(team))return;
    Side batch[4];unsigned used=1;batch[0]={first,length};
    for(unsigned i=second;i<count;++i){
        if(relation[i]!=2)continue;
        auto row=rows+i*56;
        auto h=get<u8*>(row,0);if(!h||!h[25])return;
        auto n=get<u64>(row,8);
        if(!n&&get<u8*>(h,0)==h)continue;
        if(used==4||i==unsigned(team)||!n||n>capacity-length)return;
        for(unsigned j=0;j<used;++j)if(batch[j].head==h)return;
        batch[used++]={h,u32(n)};length+=u32(n);
    }
    if(used<2)return;
    info.nodes=length;
    if(yield91&&cb!=base+bridge88::stock&&unsigned(team)<64){
        const auto bit=u64(1)<<unsigned(team);
        if(declined91&bit){
            // Do not skip the live search. Suppress only our speculative
            // scoring. The caller releases its lock before the native call.
            if(!control){info.route=partner;info.retry=bypass;return;}
            info.retry=compare;
            info.route=score(batch,used,task,self,team,cb);
            return;
        }
        if(control)return;
        info.route=score(batch,used,task,self,team,cb);
        if(info.route==partner){declined91|=bit;info.retry=learned;}
        return;
    }
    if(!control)info.route=score(batch,used,task,self,team,cb);
}
}
