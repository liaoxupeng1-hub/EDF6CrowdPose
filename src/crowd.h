#pragma once
namespace crowd {
struct Site {u32 at,hash;};
constexpr Site queues[]={
    {0x1193689,0xbe15fd92},{0x1193769,0xcf0fa6bd},{0x1193849,0x468d4c50},
    {0x1193926,0xe033ec9c},{0x1193a06,0xfa51da20},{0x1193b29,0x1d39dc99},
    {0x1193c09,0xe344dec4},{0x1193ce9,0xac612755},{0x1193dc9,0xdfdb8814},
    {0x11970cd,0xd4ac63db},{0x1199174,0x5703655e},{0x119929d,0xd45ce20f},
    {0x1199499,0x2fd6a23d},{0x1199633,0xee019544},{0x11996d3,0x880f062d},
    {0x116f67e,0xfd7cea03}
};
static bool sig(u32 r,u32 len,u32 expected){
    u8 buf[2048];
    if(len>sizeof buf||!imageRange(r,len)||!read(base+r,buf,len))return false;
    u32 h=2166136261;
    for(u32 i=0;i<len;i++)h=(h^buf[i])*16777619U;
    return h==expected;
}
static bool poolOK(){
    for(auto s:queues)if(!sig(s.at-14,31,s.hash))return false;
    return sig(0x65e90,124,0xa9e05833)&&sig(0x65f10,97,0x993e7f9a)&&
        sig(0x662e0,134,0x2102c4e3)&&sig(0x118fc00,62,0x436c98cc)&&
        sig(0x116f610,64,0x64d0f16a)&&sig(0x116f650,121,0x75ad0db1);
}
using Job=void(*)(void*,int,int);
using Publish=void(*)(u8*,Job,ptr,int);
static std::atomic_flag engaged=ATOMIC_FLAG_INIT;
static void help(u8* pool,Job job,ptr records,int n){
    // Native lock xadd issues an index to exactly one consumer. Never reset
    // the cursor here. The instruction after this wrapper still joins all workers.
    auto cursor=reinterpret_cast<volatile LONG*>(pool+44);
    if(__atomic_load_n(cursor,__ATOMIC_RELAXED)>=n)return;
    unsigned before=_mm_getcsr();
    _mm_setcsr(0x1f80);
    for(;;){
        LONG i=InterlockedExchangeAdd(cursor,1);
        if(unsigned(i)>=unsigned(n))break;
        job(records,i,1);
    }
    _mm_setcsr(before);
}
static void dispatch(u8* pool,Job job,ptr records,int n){
    Publish(base+0x65e90)(pool,job,records,n);
    if(n<64 || n>1048576 || !records ||
       (job!=Job(base+0x118fc00)&&job!=Job(base+0x116f610)) ||
       get<u64>(pool,24)<2 || get<u64>(pool,24)>128 ||
       get<ptr>(pool,32)!=records || get<int>(pool,40)!=n || get<Job>(pool,48)!=job ||
       engaged.test_and_set(std::memory_order_acquire))return;
    help(pool,job,records,n);
    engaged.clear(std::memory_order_release);
}
constexpr u32 still=0x2ca4c1, distance=0x2c8b4c, spin=0x2ca77b, rotate=0x2ca930;
static bool stillOK(){
    return sig(0x2ca350,423,0x8fb2a524)&&sig(0x11b30c0,897,0xf4db0f8d)&&sig(0x12d60c2,6,0xeeb81ddc);
}
static bool distanceOK(){return sig(0x2c8ac0,395,0x815b9055)&&sig(0x11b15b0,44,0xba30e2b2);}
static bool dropOK(){
    return sig(0x2ca610,2036,0x4c57f223)&&sig(0x64690,75,0x68184c4b)&&sig(0x12da8b2,12,0xdfa33c13);
}
// Radius depends only on the first three rows. Always submit the full live
// transform, even when only the translation changed. Retain no object pointers.
struct alignas(64) Pose {
    u8 matrix[48],radius[4];
    unsigned control;
    bool valid;
};
static Pose memo[2048];
static std::atomic<DWORD> poseThread{};
using Submit=void(*)(void*,const void*);
static void update(u8* box,const u8* mat){
    auto native=Submit(base+0x11b30c0);
    DWORD tid=GetCurrentThreadId(),zero=0;
    if(!poseThread.load(std::memory_order_relaxed))poseThread.compare_exchange_strong(zero,tid);
    if(tid!=poseThread.load(std::memory_order_relaxed)||mat!=box+112)return native(box,mat);
    auto &p=memo[get<u32>(box,200)%2048];
    unsigned mode=_mm_getcsr()&0xffc0u;
    if(p.valid && mode==p.control && !memcmp(mat,p.matrix,48)){
        // The original clamps extreme/degenerate axes before calling Umbra.
        // Cache entries are admitted only when the input needs no such change.
        u32 radius;
        memcpy(&radius,p.radius,4);
        Submit(base+0x12d60c2)(get<ptr>(box,16),mat);
        memcpy(box+80,mat+48,16);
        memcpy(box+100,&radius,4);
        return;
    }
    p.valid=false;
    native(box,mat);
    for(int j=0;j<3;j++){
        auto v=_mm_loadu_ps(reinterpret_cast<const float*>(mat+16*j));
        auto len=v*v;
        float norm=(len[1]+len[0])+len[2];
        if(!(norm>.01f && norm<10000.f))return;
    }
    memcpy(p.matrix,mat,48);memcpy(p.radius,box+100,4);
    p.control=mode;p.valid=true;
}
using MathFn=float(*)(float);
struct Angles {float angle,sine,cosine,halfSine,halfCosine;};
static Angles lut[10000];
static std::atomic<bool> ready{};
static unsigned fp;
static DWORD WINAPI init(ptr){
    auto s=get<MathFn>(base,0x1756408),c=get<MathFn>(base,0x1756400);
    if(!s||!c)return 1;
    fp=_mm_getcsr()&0xffc0u;
    for(unsigned i=0;i<10000;++i){
        float t=(float(i)*get<float>(base,0x1c3698c))*get<float>(base,0x1c369c4);
        float h=t*get<float>(base,0x1c36990);
        lut[i]={t,s(t),c(t),s(h),c(h)};
    }
    ready.store(true,std::memory_order_release);
    return 0;
}
static const Angles* lookup(float x){
    if(!ready.load(std::memory_order_acquire)||!(x>=0&&x<6.284f)||(_mm_getcsr()&0xffc0u)!=fp)return nullptr;
    const unsigned i=unsigned(x*1591.3903f+.5f);
    if(i>=10000 || std::bit_cast<unsigned>(lut[i].angle)!=std::bit_cast<unsigned>(x))return nullptr;
    return lut+i;
}
static void quaternion(float* out,float angle){
    const auto* row=lookup(angle);
    if(!row)return reinterpret_cast<void(*)(float*,float)>(base+0x64690)(out,angle);
    _mm_storeu_ps(out,_mm_setr_ps(0,row->halfSine,0,row->halfCosine));
}
static __m128 spinPair(float angle){
    const auto* row=lookup(angle);
    if(row)return _mm_setr_ps(row->sine,0,row->cosine,0);
    float s=MathFn(base+0x12da8b8)(angle),c=MathFn(base+0x12da8b2)(angle);
    return _mm_setr_ps(s,0,c,0);
}
}
