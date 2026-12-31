#pragma once
// Within fx. One snapshot per existing single-row input. Protected by the
// existing render lease. No new D3D objects, no handle or raw game pointer
// in the cache, no reuse across views or different draw families.
namespace quad97 {
static bool wanted=false,enabled=false,sampling=false;
// Observation only, no descriptor hooks. One in eight views on average.
// Equal here means adjacent inputs in a sampled view, not safe reuse.
// Do not remember a game pointer. Bytes are compared only in a live view.
struct Sample {
    u32 seed;
    bool on;
    unsigned bits,views;
    u8 bytes[3][64];
    u64 single[3],pairs[3],repeat[3];
    void clear(){bits=0;}
    void begin(){
        if(!seed)seed=0x827d3149;
        seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;
        on=!(seed&7u);views+=on;bits=0;
    }
    void see(unsigned i,const void* src){
        ++single[i];
        if(bits&(1u<<i)){
            ++pairs[i];repeat[i]+=!memcmp(src,bytes[i],bytesPerItem[i]);
        }
        memcpy(bytes[i],src,bytesPerItem[i]);bits|=1u<<i;
    }
    void show(unsigned all){
        char b[236];
        for(unsigned i=0;i<3;++i){
            if(!single[i])continue;
            snprintf(b,sizeof b,"QUAD_SAMPLE up=%llu views=%u selected=%u stride=%u single=%llu pairs=%llu repeat=%llu",
                GetTickCount64(),all,views,bytesPerItem[i],single[i],pairs[i],repeat[i]);
            logline(b);single[i]=pairs[i]=repeat[i]=0;
        }
        views=0;
    }
};
static Sample sample{};
struct Meter {u64 attempted,compared,equal,confirmed,unsafe,cool,retained;};
struct Cache {
    alignas(16) u8 bytes[3][64];
    unsigned available,pending,seen,blocked,fresh;
    u32 draws[3],hits[3],skip[3];
    Meter totals[3];
    void clear(){available=pending=seen=fresh=0;}
    void change(){
        clear();blocked=0;
        for(int i=0;i<3;++i)draws[i]=hits[i]=skip[i]=0;
    }
    void next(){
        available&=seen;
        seen=pending=0;
    }
    void pendingOnly(unsigned i){
        const auto bit=1u<<i;
        available&=~bit;pending&=~bit;fresh&=~bit;
    }
    bool tryGet(unsigned i,Slot& item,const void* data,Handle& result){
        const auto bit=1u<<i;
        bool eligible=(available&bit)&&item.gpu&&item.length==1;
        pendingOnly(i);
        if(logging)++totals[i].attempted;
        if(blocked&bit)return false;
        pending|=bit;
        if(skip[i]){
            --skip[i];if(logging)++totals[i].cool;
            return false;
        }
        const unsigned stride=bytesPerItem[i];
        if(eligible){
            if(logging)++totals[i].compared;
            const bool equal=!memcmp(data,bytes[i],stride);
            ++draws[i];hits[i]+=equal;
            if(draws[i]>=128){
                if(hits[i]<16)skip[i]=512;
                draws[i]=hits[i]=0;
            }
            if(equal){
                fresh|=bit;
                if(logging)++totals[i].equal;
                item.held.shareWith(result);
                return true;
            }
        }
        if(!skip[i]){
            memcpy(bytes[i],data,stride);
            fresh|=bit;
        }
        return false;
    }
    void flush(unsigned views){
        char line[252];
        for(int i=0;i<3;++i){
            auto& a=totals[i];
            if(!a.attempted)continue;
            snprintf(line,sizeof line,"QUAD_INPUT up=%llu views=%u stride=%u single=%llu compared=%llu same=%llu armed=%llu unsafe=%llu cool=%llu retained=%llu",
                GetTickCount64(),views,bytesPerItem[i],a.attempted,a.compared,a.equal,a.confirmed,a.unsafe,a.cool,a.retained);
            logline(line);a={};
        }
    }
};
static Cache cache{};
}
