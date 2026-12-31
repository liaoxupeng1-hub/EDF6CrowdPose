#pragma once
// Included inside fx. The same render lease as the live four-slot row
// serializes this observer. No resource or object addresses are retained.
static bool probeOn=false;

// The real four most recent long lengths are a prefix of each larger LRU.
// Hits only reorder that prefix. A successful creation exposes the exact
// fourth length displaced into this tail, or zero while filling the row.
// Keep at most 28 more, constrained by the original 4 * 16384 element budget.
struct LongShadow {
    u16 tail[28];
    unsigned count,total;
    u64 ranks[4],bytes[4];
    void clear(){count=total=0;}
    void resetWindow(){
        for(auto& x:ranks)x=0;
        for(auto& x:bytes)x=0;
    }
    void add(unsigned n,unsigned old){
        unsigned r=0;
        while(r<count&&tail[r]!=n)++r;
        unsigned b=r==count?3:r>=12?2:r>=4?1:0;
        ++ranks[b];bytes[b]+=32u*n;
        if(r<count){total-=n;--count;}
        if(old){
            if(count==28){total-=tail[27];--count;--r;}
            while(r){tail[r]=tail[r-1];--r;}
            tail[0]=u16(old);++count;
        }
        total+=n;
        while(total>4*maximum&&count)total-=tail[--count];
    }
};
static_assert(sizeof(LongShadow)==128&&small==16&&maximum==16384&&bytesPerItem[3]==32);
struct Probe {
    LongShadow shadow;
    u64 updates,creations,promoted;
    unsigned resets;
    u32 seed;
    struct Sample {u64 count,bytes,input,dispatch,peakInput,peakDispatch;} cpu[2][4];
    bool pick(){
        if(!seed)seed=0xd21c49b3;
        seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;
        return (seed&127)==0;
    }
    void cleared(){
        // Keep window counters until their corresponding FXCOUNT flush.
        if(shadow.total)++resets;
        shadow.clear();
    }
    void record(unsigned n,unsigned kind,u64 input,u64 full){
        auto& x=cpu[n>small][kind];
        ++x.count;x.bytes+=32u*n;x.input+=input;x.dispatch+=full;
        if(input>x.peakInput)x.peakInput=input;
        if(full>x.peakDispatch)x.peakDispatch=full;
    }
    __attribute__((noinline)) void flush(unsigned views){
        ProbeLog batch;
        char s[210];
        auto* a=shadow.ranks;
        auto* b=shadow.bytes;
        std::snprintf(s,sizeof s,"FXPROBE views=%u new=%llu update=%llu resets=%u ranks=%llu,%llu,%llu,%llu",
            views,creations,updates,resets,a[0],a[1],a[2],a[3]);
        batch.line(s);
        std::snprintf(s,sizeof s,"FXPOOL views=%u slots=%u promoted=%llu miss4=%llu up=%llu",
            views,longSlots,promoted,a[0]+a[1]+a[2]+a[3],GetTickCount64());
        batch.line(s);
        std::snprintf(s,sizeof s,"FXBYTES views=%u ranks=%llu,%llu,%llu,%llu",views,b[0],b[1],b[2],b[3]);
        batch.line(s);
        LARGE_INTEGER hz{};
        QueryPerformanceFrequency(&hz);
        static const char* const kinds[]={"new","update","same","promote"};
        for(int band=0;band<2;band++)for(int k=0;k<4;k++){
            auto& x=cpu[band][k];
            if(!x.count)continue;
            if(hz.QuadPart>0){
                double ns=1e9/double(hz.QuadPart);
                std::snprintf(s,sizeof s,"FXCPU views=%u kind=%s band=%s input=%llu,%llu,%llu dispatch=%llu,%llu,%llu",
                    views,kinds[k],band?"large":"small",x.count,x.bytes,u64(x.input*ns+0.5),
                    x.count,x.bytes,u64(x.dispatch*ns+0.5));
                batch.line(s);
                if(band){
                    std::snprintf(s,sizeof s,"FXPEAK views=%u kind=%s input_ns=%llu dispatch_ns=%llu",
                        views,kinds[k],u64(x.peakInput*ns+0.5),u64(x.peakDispatch*ns+0.5));
                    batch.line(s);
                }
            }
            x={};
        }
        // Log boundaries are not pool clears. Do not lose the LRU history.
        updates=creations=promoted=0;resets=0;shadow.resetWindow();
    }
};
static Probe probe{};
