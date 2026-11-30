#define ROADWORKS_TEST
#include "../src/RoadworksTraffic.cpp"
#include <fstream>
#include <iterator>
#include <cstdarg>
#include <cstdlib>
static int count;
static void Check(bool good,const char* message) {
    ++count; if(!good) { std::fprintf(stderr,"FAIL: %s\n",message); std::exit(1); }
}
static void Log(const char* fmt,...) { va_list a; va_start(a,fmt); std::vprintf(fmt,a); std::puts(""); va_end(a); }
static int Config(const char*,const char*,const char*,int fallback) {return fallback;}
static unsigned char* Near(unsigned char* anchor,size_t size) {
    uintptr_t a=reinterpret_cast<uintptr_t>(anchor)&~uintptr_t(0xffff);
    for(uintptr_t delta=0x10000;delta<0x10000000;delta+=0x10000) {
        auto p=VirtualAlloc(reinterpret_cast<void*>(a+delta),size,MEM_RESERVE|MEM_COMMIT,PAGE_EXECUTE_READWRITE);
        if(p) return static_cast<unsigned char*>(p);
    }
    return nullptr;
}
template<class T> static void Put(void* p,size_t off,T value) {std::memcpy(static_cast<unsigned char*>(p)+off,&value,sizeof(value));}
extern "C" float InvokeWalkingGateway(void* road,void* gateway,unsigned* preserved);
extern "C" unsigned CheckPredicate(void* road,void* test);
int main(int argc,char** argv) {
    if(argc!=3) return 2; // test.exe <mapped image> <expected game version>
    unsigned char road[0x400]={},job[0x1500]={},context[0x1000]={};
    Put<void*>(road,0x138,job); Put<int>(road,0x120,1);
    for(uint8_t reg : {RegRbx,RegRdi,RegRsi}) {
        Code c=RoadPredicate(reg); void* predicate=ExecutableCopy(c.bytes);
        Check(predicate!=nullptr,"allocate predicate");
        auto verify=[&](bool expected,const char* message) {
            Check(CheckPredicate(road,predicate)==(expected?3u:2u),message);
            Check((Field<uint8_t>(road,0x141)!=0 || IsRoadworks(road) || (pedestrians && IsFootpathWorks(road)))==expected,"native predicate agrees with C++ cap condition");
        };
        verify(true,"unfinished ground road accepted, RAX preserved");
        Put<uint8_t>(road,0x140,1); verify(false,"blueprint stays closed"); Put<uint8_t>(road,0x140,0);
        Put<void*>(road,0x138,nullptr); verify(false,"no construction object stays closed"); Put<void*>(road,0x138,job);
        Put<uint8_t>(job,0xea8,1); verify(false,"demolition stays closed"); Put<uint8_t>(job,0xea8,0);
        for(int kind : {1,2,8,9,13,14}) { Put<int>(road,0x12c,kind); verify(false,"non-road infrastructure unchanged"); } Put<int>(road,0x12c,0);
        for(int level : {-2,10,20,100}) {Put<int>(road,0x120,level);verify(false,"bridge/tunnel/unknown class stays closed");}
        for(int level=-1;level<=8;++level) {Put<int>(road,0x120,level);verify(true,"ground road class accepted");}
        Put<uint8_t>(road,0x141,1);Put<int>(road,0x12c,1);verify(true,"finished non-road retains native acceptance");
        Put<uint8_t>(road,0x141,0);Put<int>(road,0x12c,0);Put<int>(road,0x120,1);
        Put<int>(road,0x12c,4);
        for(int level=-1;level<=2;level++) {Put<int>(road,0x120,level);verify(true,"ground footpath accepted");}
        Put<int>(road,0x120,10);verify(false,"unfinished pedestrian bridge stays closed");
        Put<int>(road,0x120,20);verify(false,"unfinished pedestrian tunnel stays closed");
        Put<int>(road,0x120,3);verify(false,"unknown footpath class stays closed");
        Put<int>(road,0x120,1);Put<uint8_t>(road,0x140,1);verify(false,"footpath blueprint stays closed");Put<uint8_t>(road,0x140,0);
        Put<uint8_t>(job,0xea8,1);verify(false,"footpath demolition stays closed");Put<uint8_t>(job,0xea8,0);
        Put<void*>(road,0x138,nullptr);verify(false,"unfinished footpath without job stays closed");Put<void*>(road,0x138,job);
        Check(Cap(35,road)==35,"vehicle cap does not govern pedestrian paths");
        Put<int>(road,0x12c,0);
        VirtualFree(predicate,0,MEM_RELEASE);
    }
    Check(Cap(12,road)==12,"preserves slower native limit");
    Check(Cap(80,road)==20,"20 km/h cap");
    Check(Cap(0,road)==0,"stopped remains stopped");
    Check(Cap(60,nullptr)==60,"null path unchanged");
    std::ifstream input(argv[1],std::ios::binary);
    std::vector<uint8_t> image((std::istreambuf_iterator<char>(input)),std::istreambuf_iterator<char>());
    Check(image.size()>0xa00000,"mapped executable image loaded");
    auto memory=static_cast<uint8_t*>(VirtualAlloc(nullptr,image.size(),MEM_COMMIT|MEM_RESERVE,PAGE_EXECUTE_READWRITE));
    Check(memory!=nullptr,"allocate executable fixture"); std::memcpy(memory,image.data(),image.size());
    TsmHost h={};h.apiVersion=4;h.structSize=sizeof(h);h.exeBase=memory;h.exeSize=image.size();h.log=Log;h.configInt=Config;h.allocNear=Near;
    TsmPluginInfo info={};Check(TsmPluginInit(&h,&info)==0,"plugin ABI init");
    Check(SupportedImage(),"exact supported PE header");
    Check(std::strcmp(build->game,argv[2])==0,"fingerprint selects the expected game build");
    std::printf("Fixture build: WRSR %s\n",build->game);
    auto sites=Sites();for(const auto& p:sites) Check(Matches(p),p.name);
    auto route=reinterpret_cast<RouteSpeedFn>(memory+build->routeSpeed);
    auto vehicle=reinterpret_cast<VehicleSpeedFn>(memory+build->vehicleSpeed);
    float beforeRoute=route(context,road,nullptr,0,0);
    float beforeVehicle=vehicle(context,road,0,0,0);
    std::printf("Native fixture: route %.1f km/h, vehicle %.1f km/h\n",beforeRoute,beforeVehicle);
    Check(beforeRoute>20 && beforeVehicle>20,"native speeds above work-zone cap");
    unsigned char settings[0x100]={},candidate[0x80]={},previous[0x80]={},node[0x200]={},previousNode[0x200]={};
    Put<void*>(candidate,0,previous);Put<void*>(candidate,8,node);Put<void*>(candidate,0x10,road);
    Put<void*>(previous,8,previousNode);Put<void*>(road,0x20,previousNode);Put<void*>(road,0x28,node);
    Put<float>(road,0x11c,100.0f);Put<int>(settings,build->setRange,-1);Put<float>(settings,build->setMaxSpeed,120.0f);
    using EvaluateFn=float(*)(void*,void*,void*);
    auto evaluate=reinterpret_cast<EvaluateFn>(memory+build->evaluator);
    const float blocked=evaluate(settings,candidate,previous);
    std::printf("Native unfinished-road route cost: %.3f\n",blocked);
    {   // An unknown build (changed timestamp) must be refused before any write.
        auto nt=reinterpret_cast<IMAGE_NT_HEADERS64*>(memory+reinterpret_cast<IMAGE_DOS_HEADER*>(memory)->e_lfanew);
        const DWORD stamp=nt->FileHeader.TimeDateStamp; nt->FileHeader.TimeDateStamp^=0x10;
        Check(!Install(),"unknown build refused");
        nt->FileHeader.TimeDateStamp=stamp; Check(SupportedImage(),"fingerprint restored");
        for(const auto& p:Sites()) Check(Matches(p),"unknown build left image untouched");
        const DWORD size=nt->OptionalHeader.SizeOfImage; nt->OptionalHeader.SizeOfImage+=0x1000;
        Check(!Install(),"same timestamp with different image size refused");
        nt->OptionalHeader.SizeOfImage=size; Check(SupportedImage(),"fingerprint restored");
    }
    memory[sites[0].rva]^=1;
    Check(!Install(),"mismatched opcode refused");
    for(size_t n=1;n<sites.size();n++) Check(Matches(sites[n]),"no partial patch on mismatch");
    memory[sites[0].rva]^=1;
    Check(Install(),"all hooks install against real game image");
    const float openCost=evaluate(settings,candidate,previous);
    std::printf("Patched 100 m roadworks route cost: %.3f\n",openCost);
    Check(std::isfinite(openCost) && std::abs(openCost-18.0f)<0.1f,"native route evaluator accepts roadworks at 20 km/h cost");
    Check(blocked!=openCost,"unfinished road rejected before patch");
    Put<uint8_t>(road,0x140,1);Check(evaluate(settings,candidate,previous)==blocked,"native evaluator still rejects blueprint");Put<uint8_t>(road,0x140,0);
    Put<uint8_t>(job,0xea8,1);Check(evaluate(settings,candidate,previous)==blocked,"native evaluator still rejects demolition");Put<uint8_t>(job,0xea8,0);
    Put<int>(road,0x120,10);Check(evaluate(settings,candidate,previous)==blocked,"native evaluator still rejects unfinished bridge");Put<int>(road,0x120,1);
    Check(route(context,road,nullptr,0,0)==20,"patched native route speed capped");
    Check(vehicle(context,road,0,0,0)==20,"patched native vehicle speed capped");
    Put<uint8_t>(road,0x141,1);
    Check(evaluate(settings,candidate,previous)<openCost,"completed road restores faster route cost");
    Check(route(context,road,nullptr,0,0)==beforeRoute,"completed road route speed restored");
    Check(vehicle(context,road,0,0,0)==beforeVehicle,"completed road vehicle speed restored");
    Put<uint8_t>(road,0x141,0);Put<uint8_t>(road,0x140,1);
    Check(vehicle(context,road,0,0,0)==beforeVehicle,"blueprints not altered by speed hook");
    Put<uint8_t>(road,0x140,0);
    unsigned char sign[16]={};Put<int>(sign,4,10);Put<void*>(road,0x330,sign);
    Check(vehicle(context,road,0,1,0)==10,"native 10 km/h sign respected");
    Check(Field<uint8_t>(road,0x141)==0 && Field<void*>(road,0x138)==job,"construction state untouched");
    // The actual walking search must use the same coefficient as a normal mud path.
    Put<void*>(road,0x330,nullptr);Put<int>(road,0x12c,4);Put<int>(road,0x120,2);
    Put<uint8_t>(settings,5,1);Put<uint8_t>(settings,6,1);
    Put<float>(candidate,0x20,0);Put<float>(candidate,0x24,0);
    const float walkingCost=evaluate(settings,candidate,previous);
    std::printf("Native pedestrian evaluator: 100 m construction footpath cost %.3f\n",walkingCost);
    Check(std::abs(walkingCost-200.0f)<0.01f,"construction footpath weighted cost equals native mud (50%)");
    Put<uint8_t>(road,0x141,1);Put<int>(road,0x120,-1);
    Put<float>(candidate,0x20,0);Put<float>(candidate,0x24,0);
    Check(std::abs(evaluate(settings,candidate,previous)-walkingCost)<0.01f,"finished mud path and construction path have identical walking cost");
    Put<int>(road,0x120,2);Put<float>(candidate,0x20,0);Put<float>(candidate,0x24,0);
    Check(std::abs(evaluate(settings,candidate,previous)-100.0f)<0.01f,"finished best footpath returns normal walking cost");
    Put<uint8_t>(road,0x141,0);Put<uint8_t>(road,0x140,1);
    Check(evaluate(settings,candidate,previous)==blocked,"footpath blueprint excluded by native route evaluator");Put<uint8_t>(road,0x140,0);
    Put<int>(road,0x120,10);Check(evaluate(settings,candidate,previous)==blocked,"unfinished pedestrian bridge excluded by native route evaluator");Put<int>(road,0x120,2);
    Put<float>(settings,build->setReach,150);Put<float>(candidate,0x20,0);Put<float>(candidate,0x24,0);
    Check(evaluate(settings,candidate,previous)==blocked,"walking reach uses mud-speed weighted distance");Put<float>(settings,build->setReach,0);
    for(size_t site : {build->walkTiming,build->walkRoute}) {
        Put<int>(road,0x120,2);
        auto gateway=memory+site+5+Field<int32_t>(memory,site+1);
        unsigned preserved=0;
        Check(std::abs(InvokeWalkingGateway(road,gateway,&preserved)-0.5f)<0.00001f,"installed walking gateway returns native mud coefficient");
        Check(preserved==1,"walking gateway preserves native builder scratch registers R10/R11");
        Put<uint8_t>(road,0x141,1);
        Check(std::abs(InvokeWalkingGateway(road,gateway,&preserved)-1.0f)<0.00001f,"completed path movement restored");
        Put<uint8_t>(road,0x141,0);Put<uint8_t>(road,0x140,1);
        Check(std::abs(InvokeWalkingGateway(road,gateway,&preserved)-1.0f)<0.00001f,"blueprint coefficient unchanged");Put<uint8_t>(road,0x140,0);
        Put<uint8_t>(job,0xea8,1);
        Check(std::abs(InvokeWalkingGateway(road,gateway,&preserved)-1.0f)<0.00001f,"demolition coefficient unchanged");Put<uint8_t>(job,0xea8,0);
        for(int level : {-1,0,1,2}) {
            Put<int>(road,0x120,level);
            Check(std::abs(InvokeWalkingGateway(road,gateway,&preserved)-0.5f)<0.00001f,"all supported construction surfaces get native mud speed");
        }
        Put<int>(road,0x120,1);Put<int>(road,0x12c,0);
        auto resolver=memory+build->resolver;
        const float roadCoefficient=InvokeWalkingGateway(road,resolver,&preserved);
        Check(InvokeWalkingGateway(road,gateway,&preserved)==roadCoefficient,"road surface walking speed unchanged");Put<int>(road,0x12c,4);
    }
    Check(memory[build->regenCmp+6]==0x7f && memory[build->regenGuard]==0x30,"native walking-cache regeneration enabled");
    pedestrians=false;auto disabledCode=RoadPredicate(RegRbx);void* disabledTest=ExecutableCopy(disabledCode.bytes);
    Check(CheckPredicate(road,disabledTest)==2,"pedestrians setting disables unfinished footpath access");
    Put<int>(road,0x12c,0);Check(CheckPredicate(road,disabledTest)==3,"pedestrians disabled preserves road feature");
    VirtualFree(disabledTest,0,MEM_RELEASE);pedestrians=true;
    Check(!Install(),"duplicate installation refused");
    std::printf("PASS: %d checks. Native image fixtures only; not a live gameplay test.\n",count);
}
