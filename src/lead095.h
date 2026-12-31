#pragma once
// 096. Eleven ordered timestamps on the regular simulation route. Marks
// surround calls or loops; the game may skip this entire route. Keep counts
// and elapsed time for incomplete steps instead of treating them as zero.
namespace lead95 {
constexpr unsigned size=11,all=(1u<<size)-1;
static bool requested=false;
struct Marks {
    u64 at[size];
    unsigned mask;
    void put(unsigned k,u64 now){
        if(k>=size||mask>=(1u<<k)){mask=all+1;return;}
        at[k]=now;mask|=1u<<k;
    }
};
struct Summary {
    u64 full,ticks[size+1],hits[size],missed,unmarked;
    u64 peak,before[size];
    unsigned mask;
    void record(const Marks& m,u64 begin,u64 end){
        if(end<begin)return;
        auto span=end-begin,cursor=begin;
        unsigned seen=m.mask;
        for(unsigned k=0;k<size&&seen<=all;++k)if(seen&(1u<<k)){
            if(m.at[k]<cursor||m.at[k]>end)seen=all+1;
            cursor=m.at[k];
        }
        if(seen<=all)for(unsigned i=0;i<size;++i)hits[i]+=(seen>>i)&1;
        if(seen==all){
            ++full;cursor=begin;
            for(unsigned i=0;i<size;++i){ticks[i]+=m.at[i]-cursor;cursor=m.at[i];}
            ticks[size]+=end-cursor;
        }else{++missed;unmarked+=span;}
        if(span>peak){
            peak=span;mask=seen;
            for(unsigned i=0;i<size;++i)before[i]=(seen&(1u<<i))?m.at[i]-begin:0;
        }
    }
    void merge(const Summary& x){
        full+=x.full;
        for(unsigned i=0;i<=size;++i)ticks[i]+=x.ticks[i];
        for(unsigned i=0;i<size;++i)hits[i]+=x.hits[i];
        unmarked+=x.unmarked;missed+=x.missed;
        if(x.peak>peak){peak=x.peak;mask=x.mask;memcpy(before,x.before,sizeof before);}
    }
    void report(ProbeLog& log,u64 up,const char* label="LEAD_PHASES")const{
        char buf[1344];
        auto used=snprintf(buf,sizeof buf,"%s tid=%lu up=%llu count=%llu missing=%llu unsplit=%llu peak=%llu mask=%u",label,
            GetCurrentThreadId(),up,full,missed,unmarked,peak,mask);
        auto emit=[&](const char* k,const u64* arr,unsigned n){
            for(unsigned i=0;i<n;++i)used+=snprintf(buf+used,sizeof buf-used," %s%u=%llu",k,i,arr[i]);
        };
        emit("s",ticks,size+1);emit("h",hits,size);emit("p",before,size);
        log.line(buf);
    }
};
}
