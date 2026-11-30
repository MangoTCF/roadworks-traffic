// Loads the built release DLL (not the test build) against a mapped game image
// and checks the installed hooks with the game's own route evaluator and speed
// functions. Native image fixture only; not a live gameplay test.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <cstdlib>
#include <cstdarg>
#include <cmath>
#include <fstream>
#include <iterator>
#include <vector>
#include <string>
#include "../include/tesmio_api.h"
static int count; static std::string lastLog;
static void Check(bool good,const char* m){++count;if(!good){std::fprintf(stderr,"FAIL: %s\n",m);std::exit(1);}}
static void Log(const char* fmt,...){char b[1024];va_list a;va_start(a,fmt);vsnprintf(b,sizeof b,fmt,a);va_end(a);lastLog=b;std::puts(b);}
static int Config(const char*,const char*,const char*,int fallback){return fallback;}
static unsigned char* Near(unsigned char* anchor,size_t size){
    uintptr_t a=reinterpret_cast<uintptr_t>(anchor)&~uintptr_t(0xffff);
    for(uintptr_t d=0x10000;d<0x10000000;d+=0x10000){auto p=VirtualAlloc(reinterpret_cast<void*>(a+d),size,MEM_RESERVE|MEM_COMMIT,PAGE_EXECUTE_READWRITE);if(p)return static_cast<unsigned char*>(p);}
    return nullptr;
}
template<class T> static void Put(void* p,size_t o,T v){std::memcpy(static_cast<unsigned char*>(p)+o,&v,sizeof v);}
struct Sites{size_t evaluator,route,vehicle,track,special,walkTiming,walkRoute,regenCmp,regenGuard,access,alt,routeLen,vehicleLen;uint8_t reg[4];size_t setRange,setMaxSpeed,setReach;};
int main(int argc,char** argv){
    if(argc!=4) return 2; // dll_harness <dll> <image> <build name|refuse>
    // Independent copy of the expected sites (registers: 0xc3 RBX, 0xc6 RSI, 0xc7 RDI).
    struct Row{const char* name;Sites s;};
    static const Row rows[]={
        {"1.1.1.9",{0x579610,0x3bd3f0,0x3bd5f0,0x57969b,0x57aaa1,0x12bdda,0x579a51,0x438406,0x438413,0x5796b0,0x57a1d7,14,17,{0xc3,0xc3,0xc3,0xc7},0x24,0x2c,0x3c}},
        {"1.1.1.10",{0x5795a0,0x3bd330,0x3bd530,0x57962b,0x57aa31,0x12bdda,0x5799e1,0x438396,0x4383a3,0x579640,0x57a167,14,17,{0xc3,0xc3,0xc3,0xc7},0x24,0x2c,0x3c}},
        {"1.1.1.10 SOVIET.exe",{0x2da770,0x564ca0,0x564e90,0x2da7fe,0x2dbbd1,0xacf64,0x2dabbd,0x5e5ced,0x5e5cfa,0x2da813,0x2db3c4,16,15,{0xc3,0xc3,0xc3,0xc6},0x24,0x2c,0x3c}},
        {"1.2.0.9",{0x59f970,0x3dc450,0x3dc650,0x59f9fb,0x5a0f91,0x14465a,0x59fdb1,0x45ca64,0x45ca71,0x59fa10,0x5a0541,14,17,{0xc3,0xc3,0xc3,0xc7},0x28,0x30,0x40}},
        {"1.2.0.9 SOVIET.exe",{0x2df9e0,0x572430,0x572620,0x2dfa6e,0x2e0fb1,0xaef74,0x2dfe2d,0x5f896c,0x5f8979,0x2dfa83,0x2e0638,16,15,{0xc3,0xc3,0xc7,0xc6},0x28,0x30,0x40}},
    };
    const Row* row=nullptr; for(const auto& r:rows) if(!std::strcmp(r.name,argv[3])) row=&r;
    const Sites s=row?row->s:rows[0].s;
    std::ifstream in(argv[2],std::ios::binary);
    std::vector<uint8_t> image((std::istreambuf_iterator<char>(in)),std::istreambuf_iterator<char>());
    Check(image.size()>0xa00000,"image loaded");
    auto mem=static_cast<uint8_t*>(VirtualAlloc(nullptr,image.size(),MEM_COMMIT|MEM_RESERVE,PAGE_EXECUTE_READWRITE));
    std::memcpy(mem,image.data(),image.size());
    std::vector<uint8_t> pristine(image);
    HMODULE dll=LoadLibraryA(argv[1]); Check(dll!=nullptr,"release DLL loads");
    auto api=reinterpret_cast<unsigned(*)()>(GetProcAddress(dll,"TsmPluginApiVersion"));
    auto init=reinterpret_cast<int(*)(const TsmHost*,TsmPluginInfo*)>(GetProcAddress(dll,"TsmPluginInit"));
    auto start=reinterpret_cast<int(*)()>(GetProcAddress(dll,"TsmPluginStart"));
    Check(api&&init&&start,"exports present"); Check(api()==TSM_API_VERSION,"API version");
    TsmHost h={};h.apiVersion=4;h.structSize=sizeof(h);h.exeBase=mem;h.exeSize=image.size();h.log=Log;h.configInt=Config;h.allocNear=Near;
    TsmPluginInfo info={}; Check(init(&h,&info)==0,"init"); std::printf("Plugin %s %s\n",info.name,info.version);
    if(std::strcmp(argv[3],"refuse")==0) { // a DLL that does not support this image must leave it untouched
        Check(start()!=0,"unsupported image refused");
        Check(std::memcmp(mem,pristine.data(),image.size())==0,"image untouched after refusal");
        std::printf("PASS: %d checks; %s refuses this image.\n",count,info.version); return 0;
    }
    Check(row!=nullptr,"known build name");
    Check(std::strcmp(info.version,"0.2.3-experimental")==0,"plugin version string");
    unsigned char road[0x400]={},job[0x1500]={},ctx[0x1000]={},settings[0x100]={},cand[0x80]={},prev[0x80]={},node[0x200]={},prevNode[0x200]={};
    Put<void*>(road,0x138,job);Put<int>(road,0x120,1);
    Put<void*>(cand,0,prev);Put<void*>(cand,8,node);Put<void*>(cand,0x10,road);
    Put<void*>(prev,8,prevNode);Put<void*>(road,0x20,prevNode);Put<void*>(road,0x28,node);
    Put<float>(road,0x11c,100.0f);Put<int>(settings,s.setRange,-1);Put<float>(settings,s.setMaxSpeed,120.0f);
    using Eval=float(*)(void*,void*,void*); auto eval=reinterpret_cast<Eval>(mem+s.evaluator);
    using Route=float(*)(void*,void*,void*,uint8_t,uint8_t); auto route=reinterpret_cast<Route>(mem+s.route);
    using Veh=float(*)(void*,void*,int,uint8_t,uint8_t); auto veh=reinterpret_cast<Veh>(mem+s.vehicle);
    const float blocked=eval(settings,cand,prev), nativeRoute=route(ctx,road,nullptr,0,0), nativeVeh=veh(ctx,road,0,0,0);
    Check(blocked<0,"unfinished road closed natively");
    Check(start()==0,"release DLL installs");
    Check(lastLog.find(std::string("WRSR ")+argv[3]+"; installed 10 patches")!=std::string::npos,"log names build and 10 patches");
    // Exactly the declared sites changed and nothing else in the image.
    const std::pair<size_t,size_t> ranges[]={{s.track,7},{s.access,7},{s.alt,7},{s.special,7},{s.route,s.routeLen},{s.vehicle,s.vehicleLen},
        {s.walkTiming,5},{s.walkRoute,5},{s.regenCmp,7},{s.regenGuard,2}};
    size_t changed=0,outside=0;
    for(size_t i=0;i<image.size();i++) if(mem[i]!=pristine[i]) {
        changed++; bool inside=false; for(auto& r:ranges) inside=inside||(i>=r.first&&i<r.first+r.second);
        if(!inside){outside++;std::printf("unexpected write at +%zX\n",i);}
    }
    std::printf("Changed bytes in image: %zu, outside declared sites: %zu\n",changed,outside);
    Check(outside==0 && changed>=60,"only the declared patch sites changed");
    for(size_t site:{s.track,s.access,s.alt,s.special,s.walkTiming,s.walkRoute}) Check(mem[site]==0xe8,"call written at site");
    for(size_t site:{s.track,s.access,s.alt,s.special}) {
        int32_t rel; std::memcpy(&rel,mem+site+1,4); const uint8_t* pred=mem+site+5+rel;
        Check(pred[0]==0x50 && pred[1]==0x48 && pred[2]==0x8b,"predicate begins push rax; mov rax,reg");
        const size_t order[]={s.track,s.access,s.alt,s.special}; uint8_t want=0; for(int k=0;k<4;k++) if(order[k]==site) want=s.reg[k];
        Check(pred[3]==want,"predicate reads the register that holds the road at this site");
        Check(mem[site+5]==0x90 && mem[site+6]==0x90,"comparison tail padded");
    }
    for(size_t site:{s.route,s.vehicle}) Check(mem[site]==0xff && mem[site+1]==0x25,"speed entry redirected");
    Check(mem[s.regenCmp+6]==0x7f && mem[s.regenGuard]==0x30,"regeneration patch");
    const float open=eval(settings,cand,prev);
    std::printf("Release DLL: 100 m roadworks route cost %.3f\n",open);
    Check(std::abs(open-18.0f)<0.1f,"roadworks routable at 20 km/h");
    Check(route(ctx,road,nullptr,0,0)==20 && veh(ctx,road,0,0,0)==20,"speed capped");
    Put<uint8_t>(road,0x141,1);
    Check(route(ctx,road,nullptr,0,0)==nativeRoute && veh(ctx,road,0,0,0)==nativeVeh,"completion restores native speeds");
    Put<uint8_t>(road,0x141,0);Put<uint8_t>(road,0x140,1);Check(eval(settings,cand,prev)==blocked,"blueprint excluded");Put<uint8_t>(road,0x140,0);
    Put<uint8_t>(job,0xea8,1);Check(eval(settings,cand,prev)==blocked,"demolition excluded");Put<uint8_t>(job,0xea8,0);
    Put<int>(road,0x120,10);Check(eval(settings,cand,prev)==blocked,"bridge excluded");Put<int>(road,0x120,20);Check(eval(settings,cand,prev)==blocked,"tunnel excluded");
    Put<int>(road,0x12c,4);Put<int>(road,0x120,2);Put<uint8_t>(settings,5,1);Put<uint8_t>(settings,6,1);
    Put<float>(cand,0x20,0);Put<float>(cand,0x24,0);
    const float walk=eval(settings,cand,prev);
    std::printf("Release DLL: 100 m construction footpath walking cost %.3f\n",walk);
    Check(std::abs(walk-200.0f)<0.01f,"construction footpath at native mud cost");
    Put<uint8_t>(road,0x141,1);Put<float>(cand,0x20,0);Put<float>(cand,0x24,0);
    Check(std::abs(eval(settings,cand,prev)-100.0f)<0.01f,"finished footpath normal cost");
    Check(start()!=0,"second installation refused");
    std::printf("PASS: %d release-DLL checks (WRSR %s). Native image fixture only; not a live gameplay test.\n",count,argv[3]);
}
