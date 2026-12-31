#pragma once
// Ahead of the two adjacent InsectBase calls, do only arithmetic on copies.
// No new patch sites. No pending changes to an actor or to its physics world.
namespace insects {
using proxy::Matrix;
constexpr int bones=96, parts=64, block=12, lanes=3, threshold=96, classes=4;
constexpr int skOff=0x6d0, rootOff=0x1020, bodyOff=0xb10;
constexpr u32 table[2]={0x17bb798,0x17be120};
static bool valid(){
    return crowd::sig(0x11993d3,132,0x9516d928)&&
           crowd::sig(0x1195f20,58,0x3edf5eaf)&&
           crowd::sig(0x40ae80,82,0xfc02447f)&&
           crowd::sig(0x438ad0,26,0x8dbfefdc)&&
           crowd::sig(0x332cd0,8,0x60e4b65a)&&
           get<ptr>(base,table[0]+40)==base+0x40ae80&&
           get<ptr>(base,table[1]+40)==base+0x438ad0&&
           get<ptr>(base,table[0]+360)==base+0x332cd0&&
           get<ptr>(base,table[1]+360)==base+0x332cd0;
}
struct Layout {
    int n,first,stop,count,unique;
    // A closed ascending tree. Inactive bones are never sourced or published.
    u8 parent[bones],bone[parts],source[parts];
    Matrix binding[parts];
};
struct alignas(64) Item {
    Matrix local[bones],world[bones],result[parts];
    unsigned poseFlags,bodyFlags;
    bool ok;
};
// Nothing below this line in a packet is a pointer into game memory.
struct Packet {
    Layout layout[classes];
    u8 model[block];
    Item jobs[block];
    unsigned control;
    int count;
    alignas(64) std::atomic<bool> busy{};
};
static Packet packets[lanes];
static PTP_WORK works[lanes];
#ifdef FIXTURE
static std::atomic<int> jobsRun{};
static std::atomic<bool> stall{};
#endif
#pragma GCC push_options
#pragma GCC target("avx,no-fma")
static inline bool equal(const void* lhs,const void* rhs){
    auto a=(const float*)lhs,b=(const float*)rhs;
    auto d0=_mm256_xor_ps(_mm256_loadu_ps(a),_mm256_loadu_ps(b));
    auto d1=_mm256_xor_ps(_mm256_loadu_ps(a+8),_mm256_loadu_ps(b+8));
    auto d=_mm256_castps_si256(_mm256_or_ps(d0,d1));
    return _mm256_testz_si256(d,d)!=0;
}
static inline void copy64(void* d,const void* s){
    _mm256_storeu_ps((float*)d,_mm256_loadu_ps((const float*)s));
    _mm256_storeu_ps((float*)d+8,_mm256_loadu_ps((const float*)s+8));
}
static void solve(const Layout& l,Item& item,unsigned control){
    _mm_setcsr(control);
    copy64(item.world,item.local);
    for(int k=l.first;k<l.stop;k++){
        unsigned at=l.parent[k];
        if(at==255)continue;
        auto row=(const __m128*)item.world[at].v;
        auto x=_mm256_broadcast_ps(row),y=_mm256_broadcast_ps(row+1);
        auto z=_mm256_broadcast_ps(row+2),w=_mm256_broadcast_ps(row+3);
        for(int r=0;r<16;r+=8){
            auto m=_mm256_load_ps(item.local[k].v+r);
            _mm256_store_ps(item.world[k].v+r,enemyPose::pair(m,x,y,z,w));
        }
    }
    item.poseFlags=_mm_getcsr()&63;
    _mm_setcsr(control);
    proxy::Input in[parts];
    for(int i=0;i<l.unique;i++)in[i]={l.binding[i].v,item.world[l.bone[i]].v};
    item.ok=proxy::eight::run(in,item.result,l.unique);
    item.bodyFlags=_mm_getcsr()&63;
}
static void CALLBACK worker(PTP_CALLBACK_INSTANCE,void* arg,PTP_WORK){
    auto& packet=*static_cast<Packet*>(arg);
    unsigned save=_mm_getcsr();
#ifdef FIXTURE
    while(stall.load())Sleep(1);
#endif
    for(int i=0;i<packet.count;i++)solve(packet.layout[packet.model[i]],packet.jobs[i],packet.control);
    _mm_setcsr(save);
#ifdef FIXTURE
    jobsRun+=packet.count;
#endif
    packet.busy.store(false,std::memory_order_release);
}
// Thread-pool objects have the lifetime of the pinned DLL. There is no
// join on any frame, retreat or shutdown and no game code from a callback.
static bool init(){
    for(int i=0;i<lanes;i++){
        works[i]=CreateThreadpoolWork(worker,&packets[i],nullptr);
        if(!works[i]){
            while(i)CloseThreadpoolWork(works[--i]);
            return false;
        }
    }
    return true;
}
static bool shape(Layout& dst,u8* sk,proxy::Batch<parts>& live,int count){
    auto a=get<u8*>(sk,16);
    auto n=get<u64>(sk,32);
    if(n<2||n>bones||!a||(uintptr_t(a)&15)||count<8||count>parts)return false;
    int start=get<int>(a,20),end=get<int>(a,32);
    if(end==-1)end=int(n);
    if(start<1||start>=end||end>int(n))return false;
    memset(dst.parent,255,sizeof dst.parent);
    dst.parent[0]=0;
    for(int i=start;i<end;i++){
        auto r=a+272*i;
        if(r[8]!=1)continue;
        auto parent=get<u32>(r,16);
        if(parent>=unsigned(i)||dst.parent[parent]==255)return false;
        dst.parent[i]=u8(parent);
    }
    // One binding table per layout. Identical local matrices referencing
    // the same source bone need only one normalization. Keep all destinations.
    int used=0;
    for(int i=0;i<count;i++){
        auto& in=live.inputs[i];
        uintptr_t off=uintptr_t(in.world)-uintptr_t(a+176);
        if(off>=272*n||off%272||dst.parent[off/272]==255)return false;
        u8 k=u8(off/272);
        int at=0;
        for(;at<used;at++)if(dst.bone[at]==k&&equal(dst.binding[at].v,in.local))break;
        if(at==used){
            dst.bone[at]=k;
            copy64(dst.binding+at,in.local);
            ++used;
        }
        dst.source[i]=u8(at);
    }
    dst.n=int(n);dst.first=start;dst.stop=end;dst.count=count;dst.unique=used;
    return true;
}
static bool acceptPose(u8* sk,const u8* root,const Layout& l,const Item& item){
    auto a=get<u8*>(sk,16);
    if(!a||(uintptr_t(a)&15)||get<u64>(sk,32)!=u64(l.n)||
       !separate(sk,177,a,l.n*272)||!separate(root,64,a,l.n*272)||
       get<int>(a,20)!=l.first||!equal(root,item.local))return false;
    int stop=get<int>(a,32);
    if((stop==-1?l.n:stop)!=l.stop)return false;
    for(int i=l.first;i<l.stop;i++){
        auto r=a+272*i;
        if(l.parent[i]==255){if(r[8]==1)return false;continue;}
        if(r[8]!=1||get<int>(r,16)!=l.parent[i]||!equal(r+112,item.local+i))return false;
    }
    // No game writes until all the inputs have been checked.
    sk[176]=1;
    copy64(a+176,item.world);
    for(int i=l.first;i<l.stop;i++)
        if(l.parent[i]!=255)copy64(a+272*i+176,item.world+i);
    _mm_setcsr(_mm_getcsr()|item.poseFlags);
    return true;
}
static bool acceptBody(const Layout& l,const Item& item,proxy::Batch<parts>& b,int count){
    if(!item.ok||count!=l.count)return false;
    for(int i=0;i<count;i++){
        auto j=l.source[i];
        // Validate the actual live world as well, even at adjacent callsites.
        if(!equal(b.inputs[i].local,l.binding+j)||!equal(b.inputs[i].world,item.world+l.bone[j]))return false;
    }
    for(int i=0;i<count;i++)copy64(b.nodes[i]+96,item.result+l.source[i]);
    _mm_setcsr(_mm_getcsr()|item.bodyFlags);
    return true;
}
#pragma GCC pop_options

// Only the owner of targets::window (the native object loop) touches this
// state. The callback has no reference to it. The lookup keys are numbers,
// never dereferenced, and cleared logically at every end of pass.
struct Key {uintptr_t value;unsigned batch;int lane,index;};
struct Pair {u64 ticks{},actors{},bonesSeen{},partsSeen{};};
// A model is a complete dependency tree and ordered bind signature. The
// table contains only numbers. Even a stale or colliding one-byte hint
// can only select a prediction, never authorize a write.
struct Models {
    Layout catalog[classes];
    u8 hints[8192];
    int count,current;
    void clear(){ count=current=0;memset(hints,0,sizeof hints); }
    static unsigned index(uintptr_t id){
        return unsigned(((id>>4)*0x9e3779b97f4a7c15ULL)>>51);
    }
    void remember(uintptr_t id,int k){
        current=k;hints[index(id)]=u8(k+1);
    }
    int choose(uintptr_t id,u64 n)const{
        int k=int(hints[index(id)])-1;
        if(k>=0&&k<count&&u64(catalog[k].n)==n)return k;
        if(count&&u64(catalog[current].n)==n)return current;
        for(int i=0;i<count;i++)if(u64(catalog[i].n)==n)return i;
        return -1;
    }
    static bool sameShape(const Layout& a,const Layout& b){
        return a.n==b.n&&a.first==b.first&&a.stop==b.stop&&a.count==b.count&&a.unique==b.unique&&
            !memcmp(a.parent,b.parent,b.n)&&!memcmp(a.source,b.source,b.count)&&
            !memcmp(a.bone,b.bone,b.unique)&&!memcmp(a.binding,b.binding,b.unique*sizeof(Matrix));
    }
    // Learn only at the original site, with an already prepared live batch.
    int learn(u8* sk,proxy::Batch<parts>& live,int count){
        Layout candidate;
        if(!shape(candidate,sk,live,count))return -1;
        int k=0;
        for(;k<this->count;k++)if(sameShape(catalog[k],candidate))return k;
        if(k>=classes)return -1;
        // Do not copy unused, uninitialized entries.
        auto& d=catalog[k];
        d.n=candidate.n;d.first=candidate.first;d.stop=candidate.stop;
        d.count=count;d.unique=candidate.unique;
        memcpy(d.parent,candidate.parent,d.n);
        memcpy(d.source,candidate.source,count);
        memcpy(d.bone,candidate.bone,d.unique);
        memcpy(d.binding,candidate.binding,d.unique*sizeof(Matrix));
        this->count++;
        return k;
    }
};
static Models models[2];
struct Control {
    int pairs{},wins{},off{}; // 0 calibrating, 1 parked, 2 retained, 3 cooling down
    Pair last{},total[2]{};
    int attempts{},thin{},remaining{},population{},cooldowns{},retained{};
    const char* reason="calibration";
};
struct Run {
    int kind=-1;
    bool trial{},timing{},learned{},exhausted{};
    int seen[2]{},match{},head{},sent{},taken{},hits{},ready{},dedup{},packetsSent{};
    unsigned serial[lanes]{};
    u64 started{};
    uintptr_t waiting{},first{};
    Key map[256]{};
    unsigned copied[lanes]{};
    int modelUsed[classes]{},choice=-1,checks{},skipped{},late{},rejectPose{},rejectBody{};
    Pair cost{};
    const Packet* owner{};
    const Item* result{};
};
struct History {
    Control select[2];
    int seen[2]{};
    u32 prevStep{};
    uintptr_t scene{};
    u64 freq{},tried{},sent{},ready{},pose{},committed{},uniqueSaved{};
};
static Run pass;
static History history;
static bool faulted;
static u64 tick(){LARGE_INTEGER q;QueryPerformanceCounter(&q);return q.QuadPart;}
static void open(u8* scene){
    targets::begin(scene);
    auto& w=targets::window;
    if(!w.active||w.depth!=1)return;
    auto& h=history;
    if(!h.freq){
        LARGE_INTEGER f;QueryPerformanceFrequency(&f);h.freq=f.QuadPart;
    }
    if(h.scene!=uintptr_t(scene)||w.step<h.prevStep){
        models[0].clear();models[1].clear();
        h.scene=uintptr_t(scene);h.tried=h.sent=h.ready=h.pose=h.committed=h.uniqueSaved=0;
        h.select[0]={};h.select[1]={};h.seen[0]=h.seen[1]=0;
    }
    h.prevStep=w.step;
    pass.kind=-1;pass.waiting=0;
    pass.seen[0]=pass.seen[1]=0;
    if(faulted)return;
    bool available[2]{};
    for(int i=0;i<2;i++){
        auto& s=h.select[i];
        if(s.off==3){
            // A cooldown consumes no extra per-actor scans. Recheck on
            // material population growth or after a bounded quiet interval.
            if(s.remaining>0)--s.remaining;
            if(s.remaining&&h.seen[i]<s.population+s.population/2)continue;
            if(h.seen[i]<threshold)continue;
            s.off=0;models[i].clear();
        }
        available[i]=s.off!=1&&h.seen[i]>=threshold;
    }
    int k=h.seen[1]>h.seen[0]?1:0;
    if(!available[k])k^=1;
    if(!available[k])return;
    auto& c=h.select[k];
    pass.kind=k;
    pass.trial=c.off==2||c.last.actors!=0;
    pass.timing=c.off==0;
    pass.learned=pass.exhausted=false;
    pass.match=pass.head=pass.sent=pass.taken=pass.hits=pass.ready=pass.dedup=pass.packetsSent=0;
    pass.first=0;pass.cost={};
    pass.checks=pass.skipped=pass.late=pass.rejectPose=pass.rejectBody=0;
    for(auto& count:pass.modelUsed)count=0;
    if(pass.trial){
        for(auto& key:pass.map)key.value=0;
        for(auto& mask:pass.copied)mask=0;
    }
}
static void total(Pair& a,const Pair& b){
    a.ticks+=b.ticks;a.actors+=b.actors;a.bonesSeen+=b.bonesSeen;a.partsSeen+=b.partsSeen;
}
static bool closeCount(u64 a,u64 b){return a*10>=b*9&&b*10>=a*9;}
static u64 nanos(const Pair& a){
    return !a.actors?0:u64(double(a.ticks)*1e9/double(history.freq)/a.actors+.5);
}
static void cool(Control& c,const Run& r,const char* reason){
    int backoff=c.cooldowns<5?c.cooldowns+1:5;
    c={};c.off=3;c.reason=reason;c.cooldowns=backoff;
    c.remaining=30<<backoff;
    c.population=r.kind>=0&&r.seen[r.kind]>=threshold?r.seen[r.kind]:threshold;
}
static void decide(Control& c,const Run& r){
    auto& s=r.cost;
    if(c.off==2){
        if(r.seen[r.kind]>=threshold){
            c.thin=r.sent<48||r.hits*4<r.sent*3?c.thin+1:0;
            if(c.thin>=3)return cool(c,r,"coverage");
            // A scene can change substantially without a generation change.
            if(++c.retained>=600)return cool(c,r,"recheck");
        }
        return;
    }
    // Equal clocks bracket the two already-adjacent calls on both arms.
    // This includes template preparation, copying, submission, verification,
    // late jobs and the fallback cost. It excludes the common Havok finish.
    if(!r.trial){
        if(s.actors>=threshold){c.last=s;c.thin=0;}
        else if(++c.thin>=3)cool(c,r,"eligible");
        return;
    }
    if(!r.sent)return cool(c,r,"noqueue");
    ++c.attempts;
    auto a=c.last;
    c.last={};
    if(r.sent>=48&&s.actors>=threshold&&closeCount(s.actors,a.actors)&&
       closeCount(s.partsSeen,a.partsSeen)&&closeCount(s.bonesSeen,a.bonesSeen)){
        total(c.total[0],a);total(c.total[1],s);
        c.pairs++;
        if(nanos(s)<nanos(a)&&r.hits*4>=3*r.sent&&r.sent>=48)c.wins++;
    }
    if(c.pairs>=3&&!c.wins&&nanos(c.total[1])>=nanos(c.total[0])){
        c.off=1;c.reason="slower";return;
    }
    if(c.pairs>=6){
        bool faster=nanos(c.total[1])*100<nanos(c.total[0])*95;
        if(c.wins>=4&&faster){c.off=2;c.reason="faster";return;}
        if(faster)return cool(c,r,"coverage");
        c.off=1;c.reason="no_gain";return;
    }
    if(c.attempts>=12)return cool(c,r,"unpaired");
}
static void close(u8* scene){
    auto& w=targets::window;
    if(w.active&&w.depth==1){
        auto& h=history;
        h.seen[0]=pass.seen[0];h.seen[1]=pass.seen[1];
        if(pass.kind>=0&&!faulted){
            auto& c=h.select[pass.kind];
            int old=c.off;
            decide(c,pass);
            if(pass.trial){
                h.tried++;h.sent+=pass.sent;h.ready+=pass.ready;h.pose+=pass.taken;
                h.committed+=pass.hits;h.uniqueSaved+=pass.dedup;
            }
            if(logging&&((old!=c.off&&(c.off!=3||c.cooldowns<=2))||
                         (pass.trial&&(h.tried==1||h.tried%600==0)))){
                char msg[220];
                snprintf(msg,sizeof msg,"INSECT kind=%s mode=%s pairs=%d wins=%d old_ns=%llu new_ns=%llu queued=%llu ready=%llu pose=%llu proxy=%llu dup=%llu",
                    pass.kind?"spider":"ant",c.off==2?"keep":c.off==3?"cool":c.off?"park":"probe",c.pairs,c.wins,
                    nanos(c.total[0]),nanos(c.total[1]),h.sent,h.ready,h.pose,h.committed,h.uniqueSaved);
                logline(msg);
                snprintf(msg,sizeof msg,"INSECT_DETAIL reason=%s wait=%d seen=%d eligible=%llu skipped=%d models=%d used=%d,%d,%d,%d late=%d poseMiss=%d bodyMiss=%d",
                    c.reason,c.remaining,pass.seen[pass.kind],pass.cost.actors,pass.skipped,models[pass.kind].count,
                    pass.modelUsed[0],pass.modelUsed[1],pass.modelUsed[2],pass.modelUsed[3],pass.late,pass.rejectPose,pass.rejectBody);
                logline(msg);
            }
        }
        pass.kind=-1;pass.waiting=0;pass.result=nullptr;pass.owner=nullptr;
    }
    targets::end(scene);
}
static unsigned hash(uintptr_t v){return unsigned(((v>>4)*0x9e3779b97f4a7c15ULL)>>56);}
struct Scan {int lane;uintptr_t id[block];};
// Speculation is restricted to the original root array during slot 5. Read
// the array anew for each block. Never follow a future part, bind or node.
#pragma GCC push_options
#pragma GCC target("avx,no-fma")
static __attribute__((noinline)) int capture(void* opaque){
    auto& s=*static_cast<Scan*>(opaque);
    auto& w=targets::window;
    if(get<ptr>(base,ant::systemPtr)!=w.system||get<u32>(w.system,0xce0)!=w.step||
       get<ptr>(w.system,0x68)!=w.scene)return 0;
    auto list=get<u8*>(w.system,0x448);
    auto n=get<u64>(w.system,0x458);
    if(!list||n<threshold||n>65536)return 0;
    auto& dst=packets[s.lane];
    auto& book=models[pass.kind];
    int j=0,limit=pass.head+2048;
    for(;pass.head<int(n)&&pass.head<limit&&j<block;){
        auto a=get<u8*>(list,8*pass.head++);
        if(pass.first){
            if(uintptr_t(a)==pass.first)pass.first=0;
            continue;
        }
        if(!a||(uintptr_t(a)&15)||get<ptr>(a,0)!=base+table[pass.kind]||
           get<ptr>(a,0x38)||(a[0x18]&4)||a[0x2e8])continue;
        auto sk=a+skOff;
        auto b=get<u8*>(sk,16);
        if(!b||(uintptr_t(b)&15))continue;
        int route=book.choose(uintptr_t(a),get<u64>(sk,32));
        if(route<0)continue;
        auto& l=book.catalog[route];
        dst.model[j]=u8(route);
        auto& job=dst.jobs[j];
        copy64(job.local,a+rootOff);
        for(int i=l.first;i<l.stop;i++)
            if(l.parent[i]!=255)copy64(job.local+i,b+272*i+112);
        s.id[j++]=uintptr_t(a);
    }
    return j;
}
#pragma GCC pop_options
static void issue(){
    if(pass.exhausted)return;
    int lane=pass.packetsSent%lanes;
    auto& p=packets[lane];
    if(p.busy.load(std::memory_order_acquire))return;
    // Even a short, unsubmitted tail may overwrite a slot's local inputs.
    // Retire the old keys before capture, not only on successful submission.
    ++pass.serial[lane];
    Scan scan{lane,{}};
    int n=ant::checked(nullptr,capture,&scan);
    if(n<0){
        faulted=true;pass.exhausted=true;
        logline("INSECT OFF lookahead read failed; stock order maintained");
        return;
    }
    if(n<block)pass.exhausted=true;
    if(n<4)return;
    for(int i=0;i<n;i++){
        unsigned k=p.model[i];
        if(!(pass.copied[lane]&(1u<<k))){
            p.layout[k]=models[pass.kind].catalog[k];
            pass.copied[lane]|=1u<<k;
        }
    }
    ++pass.packetsSent;
    for(int j=0;j<n;j++){
        auto id=scan.id[j];
        auto index=hash(id);
        for(int probe=0;probe<4;probe++,index=(index+1)&255){
            auto& key=pass.map[index];
            if(!key.value||pass.serial[key.lane]!=key.batch||probe==3){
                key={id,pass.serial[lane],lane,j};break;
            }
        }
    }
    p.control=_mm_getcsr()&0xffc0;p.count=n;
    pass.sent+=n;
    p.busy.store(true,std::memory_order_release);
    SubmitThreadpoolWork(works[lane]);
}
static bool use(u8* sk,const u8* root,uintptr_t id){
    unsigned h=hash(id);
    for(int i=0;i<4;i++,h=(h+1)&255){
        auto& key=pass.map[h];
        if(key.value!=id||pass.serial[key.lane]!=key.batch)continue;
        key.value=0;
        auto& work=packets[key.lane];
        if(work.busy.load(std::memory_order_acquire)||work.control!=(_mm_getcsr()&0xffc0)){
            ++pass.late;return false;
        }
        ++pass.ready;
        auto& job=work.jobs[key.index];
        pass.choice=int(work.model[key.index]);
        if(!acceptPose(sk,root,work.layout[pass.choice],job)){++pass.rejectPose;return false;}
        pass.owner=&work;pass.result=&job;++pass.taken;
        return true;
    }
    return false;
}
static bool mainPass(){
    auto& w=targets::window;
    return w.active&&w.depth==1&&!w.busy&&!faulted;
}
static void pose(u8* sk,const u8* root){
    if(!mainPass()||uintptr_t(root)!=uintptr_t(sk)+rootOff-skOff||
       (uintptr_t(root)&15))return enemyPose::update(sk,root);
    pass.waiting=0;
    auto a=reinterpret_cast<u8*>(uintptr_t(sk)-skOff);
    auto vt=get<ptr>(a,0);
    int k=vt==base+table[0]?0:vt==base+table[1]?1:-1;
    if(k<0||a[0x2e8]||(a[0x18]&4)||get<ptr>(a,0x38))return enemyPose::update(sk,root);
    ++pass.seen[k];
    if(pass.kind!=k||(_mm_getcsr()&0x1f80)!=0x1f80)return enemyPose::update(sk,root);
    if(pass.timing)pass.started=tick();
    pass.waiting=uintptr_t(a)+bodyOff;
    pass.result=nullptr;pass.choice=-1;
    if(pass.trial&&pass.learned&&use(sk,root,uintptr_t(a)))return;
    enemyPose::update(sk,root);
}
static void body(u8* c){
    if(!mainPass()||pass.kind<0||pass.waiting!=uintptr_t(c))return proxy::update(c);
    pass.waiting=0;
    auto data=get<u8*>(c,0x78);
    u64 n=get<u64>(c,0x88);
    auto a=reinterpret_cast<u8*>(uintptr_t(c)-bodyOff);
    auto sk=a+skOff;
    int count;
    unsigned csr=_mm_getcsr();
    proxy::Batch<parts> b;
    if(!data||n<8||n>parts||(csr&0x1f80)!=0x1f80||
       !proxy::prepare(data,int(n),b,count)||count<8){
        // A window with many mixed bodies is not suitable for this path.
        ++pass.skipped;
        return proxy::update(c);
    }
    bool used=pass.result&&pass.owner->control==(csr&0xffc0)&&
              acceptBody(pass.owner->layout[pass.choice],*pass.result,b,count);
    if(used){
        ++pass.hits;pass.dedup+=count-pass.owner->layout[pass.choice].unique;
        ++pass.modelUsed[pass.choice];
        models[pass.kind].remember(uintptr_t(a),pass.choice);
    }else{
        if(pass.result)++pass.rejectBody;
        if(!proxy::repeat::run(b.inputs,b.results,count)){
            _mm_setcsr(csr);
            ++pass.skipped;
            return Sync(base+0x6ed800)(c);
        }
        if(pass.trial&&pass.checks<12){
            auto& book=models[pass.kind];
            bool unknown=book.choose(uintptr_t(a),get<u64>(sk,32))<0;
            if(unknown||pass.choice>=0){
                ++pass.checks;
                int slot=book.learn(sk,b,count);
                if(slot>=0)book.remember(uintptr_t(a),slot);
            }
        }
        for(int i=0;i<count;i++)memcpy(b.nodes[i]+96,b.results+i,64);
    }
    if(pass.trial){
        if(!pass.learned){
            if(!pass.exhausted&&models[pass.kind].count){
                pass.learned=true;pass.first=uintptr_t(a);issue();issue();
            }else if(++pass.match>=12)pass.exhausted=true;
        }else if(++pass.match>=block){
            pass.match=0;issue();
        }
    }
    if(pass.timing){
        ++pass.cost.actors;pass.cost.bonesSeen+=get<u64>(sk,32);pass.cost.partsSeen+=count;
        pass.cost.ticks+=tick()-pass.started;
    }
    nodes::finish(c+0x110);
}
}
