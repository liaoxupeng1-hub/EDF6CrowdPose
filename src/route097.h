#pragma once
// Included in frame94. CPU wall time (including waits). These are children
// of s1 and s10, NOT additional costs, and not GPU timers.
namespace route97 {
constexpr unsigned count=6;
static bool on=false;
struct Step {u64 t[count],n[count],longest[count];};
struct Sample {
    Step sum;
    u64 matched[count],peak,partial;
    void mergeStep(const Step& z){
        for(unsigned i=0;i<count;++i){
            sum.t[i]+=z.t[i];sum.n[i]+=z.n[i];
            if(sum.longest[i]<z.longest[i])sum.longest[i]=z.longest[i];
        }
    }
    void add(const Step& z,u64 span,bool complete){
        if(!complete)++partial;
        else mergeStep(z);
        if(span>peak){
            peak=span;
            if(complete)memcpy(matched,z.t,sizeof matched);
            else memset(matched,0,sizeof matched);
        }
    }
    void merge(const Sample& p){
        mergeStep(p.sum);partial+=p.partial;
        if(peak<p.peak){peak=p.peak;memcpy(matched,p.matched,sizeof matched);}
    }
    void print(ProbeLog& log,u64 up,const char* label)const{
        char text[1024];
        int k=snprintf(text,sizeof text,"%s tid=%lu up=%llu peak=%llu partial=%llu",label,GetCurrentThreadId(),up,peak,partial);
        for(unsigned i=0;i<count;++i)
            k+=snprintf(text+k,sizeof text-k," n%u=%llu t%u=%llu m%u=%llu p%u=%llu",
                i,sum.n[i],i,sum.t[i],i,sum.longest[i],i,matched[i]);
        log.line(text);
    }
};
struct Extra {
    Sample valid,slow;
    Cost gaps,worst;
    lead95::Summary lead;
};
}
