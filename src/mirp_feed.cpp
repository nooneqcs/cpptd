#include "mirp_feed.h"
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <vector>
#include <thread>
#include <chrono>
#include "mirp.h"
#include "decode.h"
#include "delta.h"
#include "orderbook.h"
#include "derived.h"
using namespace smdp;

void ctp::MirpFeed::run(const std::string& path,int target,double codec,double tick){
    FILE* f=fopen(path.c_str(),"rb"); if(!f){ perror("pcap"); return; }
    fseek(f,0,SEEK_END); long sz=ftell(f); fseek(f,0,SEEK_SET);
    std::vector<uint8_t> d((size_t)sz);
    if(fread(d.data(),1,(size_t)sz,f)!=(size_t)sz){ fclose(f); return; } fclose(f);

    long ms_per_slice = 500;
    if (const char* sp = getenv("MIRP_SPEED")) { double f = atof(sp); if (f > 0) ms_per_slice = (long)(500.0 / f); }

    OrderBook ob; ob.SetCodec(codec,tick);
    size_t off=24;
    auto next_slice=std::chrono::steady_clock::now();
    while(off+16<=d.size()){
        uint32_t incl; memcpy(&incl,&d[off+8],4); off+=16;
        if(off+incl>d.size()) break;
        const uint8_t* p=&d[off]; off+=incl;
        if(incl<42||p[12]!=0x08||p[13]!=0x00) continue;
        int ihl=(p[14]&0x0f)*4; int u=14+ihl;
        if((int)incl<u+8||p[14+9]!=17) continue;
        uint32_t ml=(uint32_t)((p[u+4]<<8)|p[u+5])-8; if(ml<24) continue;
        MirpHeader h; if(ParseMirpHeader(p+u+8,ml,h)!=0) continue;

        const uint8_t* q=p+u+8+sizeof(MirpHeader);
        const uint8_t* e=p+u+8+ml; bool cur=false;
        while(q+4<=e){
            uint16_t fid; int16_t fs; memcpy(&fid,q,2); memcpy(&fs,q+2,2);
            if(fs<=0) break;
            const uint8_t* b=q+4; q=b+fs; if(q>e) break;
            if(fid==0x0003){
                ContractDeltaHead ch{}; DomainRef dr{(int16_t)fid,fs,b};
                if(DecodeContractHead(dr,ch)>=0) cur=(ch.InstrumentNo==(uint32_t)target);
            } else if(cur && fid==0x1001){
                PriceLevelDelta ev{}; DomainRef dr{(int16_t)fid,fs,b};
                if(DecodePriceLevelDelta(dr,ev)>=0) ob.ApplyDelta(ev,codec,tick);
            }
        }
        if((h.Flag&0x10)==0){
            int bd=ob.DepthBid(), ad=ob.DepthAsk();
            if(bd>0 && ad>0){
                TickMsg t;
                t.inst = getenv("MIRP_INST") ? getenv("MIRP_INST") : "au2612";
                t.bid1=codec+ob.TopBid(0).off*tick;
                t.ask1=codec+ob.TopAsk(0).off*tick;
                t.tsc=rdtsc_now();
                if(tick_cb) tick_cb(t);
            }
            next_slice+=std::chrono::milliseconds(ms_per_slice);
            std::this_thread::sleep_until(next_slice);
        }
    }
}
