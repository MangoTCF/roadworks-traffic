// SPDX-License-Identifier: GPL-3.0-only
// Roadworks Traffic: WRSR 1.1.1.9, 1.1.1.10 and 1.2.0.9 (SOVIET64.exe and SOVIET.exe), TesmioLoader API 4.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <cmath>
#include <vector>
#include "../include/tesmio_api.h"

static const TsmHost* host;
static float speedKmh = 20.0f;
static bool pedestrians = true;
static bool rebuildWalking = true;
static bool allowLegacyBuilds = true;
static const char* ini = "plugins\\RoadworksTraffic.ini";
static constexpr const char* section = "RoadworksTraffic";

static constexpr int roadLevelOffset = 0x120;
static constexpr int roadSublevelOffset = 0x124;
static constexpr int minRoadLevel = -1;
static constexpr int maxRoadLevel = 8;
static constexpr int roadSublevels = 3;

struct SurfaceSetting {
    int level, sublevel;
    const char* key;
};
// Stock road tools supply these level/sublevel pairs. Unknown ground roads
// inherit the global cap, so an unfamiliar variant can still be traversed.
static constexpr SurfaceSetting surfaceSettings[] = {
    {-1, 0, "speed_mud_kmh"},
    { 0, 0, "speed_gravel_kmh"},
    { 1, 0, "speed_asphalt_kmh"},
    { 1, 1, "speed_panels_kmh"},
    { 1, 2, "speed_brick_kmh"},
    { 2, 0, "speed_asphalt_sidewalks_kmh"},
    { 2, 1, "speed_brick_sidewalks_kmh"},
    { 3, 0, "speed_asphalt_trolleybus_kmh"},
    { 3, 1, "speed_brick_trolleybus_kmh"},
    { 4, 0, "speed_asphalt_tram_kmh"},
    { 4, 1, "speed_panels_tram_kmh"},
    { 4, 2, "speed_brick_tram_kmh"},
    { 8, 0, "speed_single_lane_kmh"},
};
static float surfaceSpeeds[maxRoadLevel - minRoadLevel + 1][roadSublevels];

static unsigned ReadSurfaceSpeeds() {
    const bool legacySpeedMode = host->configInt(ini, section, "legacy_speed_mode", 0) != 0;
    unsigned overrides = 0;
    for (const auto& surface : surfaceSettings) {
        int cap = legacySpeedMode ? 0 : host->configInt(ini, section, surface.key, 0);
        if (cap < 0 || cap > 60) {
            host->log("RoadworksTraffic: %s must be 0..60; using speed_kmh.", surface.key);
            cap = 0;
        }
        surfaceSpeeds[surface.level - minRoadLevel][surface.sublevel] = static_cast<float>(cap);
        if (cap) ++overrides;
    }
    // The brick tram tool specifies 2/2. The native road-speed resolver
    // also identifies the tram variant in the 4/2 slot.
    surfaceSpeeds[2 - minRoadLevel][2] = surfaceSpeeds[4 - minRoadLevel][2];
    return overrides;
}

template<class T> static T Field(const void* p, size_t offset) {
    T value; std::memcpy(&value, static_cast<const uint8_t*>(p) + offset, sizeof(value));
    return value;
}
// No writes to road/building state: construction and saves remain native.
static bool IsRoadworks(const void* road) {
    if (!road || Field<uint8_t>(road, 0x141) || Field<uint8_t>(road, 0x140)) return false;
    if (Field<int>(road, 0x12c) != 0) return false; // native road system, not rail/water/etc.
    const int level = Field<int>(road, roadLevelOffset);
    if (level < minRoadLevel || level > maxRoadLevel) return false; // bridges 10, tunnels 20 excluded
    const void* job = Field<const void*>(road, 0x138);
    return job && !Field<uint8_t>(job, 0xea8); // demolition retains native closure
}
[[maybe_unused]] static bool IsFootpathWorks(const void* path) {
    if (!path || Field<uint8_t>(path,0x141) || Field<uint8_t>(path,0x140)) return false;
    if (Field<int>(path,0x12c)!=4) return false;
    int level=Field<int>(path,0x120);
    if(level < -1 || level > 2) return false;
    const void* job=Field<const void*>(path,0x138);
    return job && !Field<uint8_t>(job,0xea8);
}
static float Cap(float nativeSpeed, const void* road) {
    if (!IsRoadworks(road)) return nativeSpeed;
    const int level = Field<int>(road, roadLevelOffset);
    const int sublevel = Field<int>(road, roadSublevelOffset);
    float limit = speedKmh;
    if (sublevel >= 0 && sublevel < roadSublevels) {
        const float override = surfaceSpeeds[level - minRoadLevel][sublevel];
        if (override > 0.0f) limit = override;
    }
    return nativeSpeed > limit ? limit : nativeSpeed;
}
using RouteSpeedFn = float(*)(void*, void*, void*, uint8_t, uint8_t);
using VehicleSpeedFn = float(*)(void*, void*, int, uint8_t, uint8_t);
static RouteSpeedFn originalRouteSpeed;
static VehicleSpeedFn originalVehicleSpeed;
static float RouteSpeed(void* context, void* road, void* node, uint8_t traffic, uint8_t signs) {
    return Cap(originalRouteSpeed(context, road, node, traffic, signs), road);
}
static float VehicleSpeed(void* context, void* road, int point, uint8_t signs, uint8_t ignoreWear) {
    return Cap(originalVehicleSpeed(context, road, point, signs, ignoreWear), road);
}

struct Code {
    std::vector<uint8_t> bytes;
    void add(std::initializer_list<uint8_t> b) { bytes.insert(bytes.end(), b); }
    void dword(int32_t x) { auto p = reinterpret_cast<uint8_t*>(&x); bytes.insert(bytes.end(),p,p+4); }
    size_t branch(uint8_t condition) { add({0x0f,condition}); size_t p=bytes.size(); dword(0); return p; }
    void resolve(size_t p, size_t target) { int32_t rel = static_cast<int32_t>(target-p-4); std::memcpy(bytes.data()+p,&rel,4); }
};
// ModRM bytes of MOV RAX,reg for the register holding the road at a site.
enum : uint8_t { RegRbx=0xc3, RegRsi=0xc6, RegRdi=0xc7 };
// Called in place of CMP byte [RBX/RSI/RDI+141],0. Preserves every register;
// produces the same ZF for finished paths and a clear ZF for eligible roadworks.
// Uses no C++ calls, floating registers, global state, or game-state writes.
static Code RoadPredicate(uint8_t roadReg) {
    Code c; c.add({0x50,0x48,0x8b,roadReg}); // push rax; mov rax,road
    c.add({0x80,0xb8,0x41,0x01,0x00,0x00,0x00});
    size_t finished=c.branch(0x85);
    c.add({0x80,0xb8,0x40,0x01,0x00,0x00,0x00});
    size_t blueprint=c.branch(0x85);
    c.add({0x83,0xb8,0x2c,0x01,0x00,0x00,0x00});
    size_t isRoad=c.branch(0x84);
    c.add({0x83,0xb8,0x2c,0x01,0x00,0x00,static_cast<uint8_t>(pedestrians?4:0)});
    size_t otherType=c.branch(0x85);
    c.add({0x83,0xb8,0x20,0x01,0x00,0x00,0x02});
    size_t footBridge=c.branch(0x8f);
    c.resolve(isRoad,c.bytes.size());
    c.add({0x83,0xb8,0x20,0x01,0x00,0x00,0xff});
    size_t below=c.branch(0x8c);
    c.add({0x83,0xb8,0x20,0x01,0x00,0x00,0x08});
    size_t above=c.branch(0x8f);
    c.add({0x48,0x8b,0x80,0x38,0x01,0x00,0x00,0x48,0x85,0xc0});
    size_t noJob=c.branch(0x84);
    c.add({0x80,0xb8,0xa8,0x0e,0x00,0x00,0x00});
    size_t demolition=c.branch(0x85);
    c.add({0x48,0x85,0xc0}); // job is nonnull: ZF=0
    size_t accepted=c.branch(0x85);
    size_t reject=c.bytes.size(); c.add({0x31,0xc0}); // ZF=1
    size_t done=c.bytes.size(); c.add({0x58,0xc3}); // pop rax; ret (flags unchanged)
    for(size_t p : {blueprint,otherType,footBridge,below,above,noJob,demolition}) c.resolve(p,reject);
    c.resolve(finished,done); c.resolve(accepted,done);
    return c;
}

struct Patch {
    size_t rva;
    const char* name;
    std::vector<uint8_t> before, after;
};
static void AbsoluteJump(std::vector<uint8_t>& b, const void* destination) {
    b.insert(b.end(), {0xff,0x25,0,0,0,0});
    auto p=reinterpret_cast<const uint8_t*>(&destination); b.insert(b.end(),p,p+8);
}
static bool WriteBytes(void* p,const std::vector<uint8_t>& bytes) {
    DWORD old;
    if (!VirtualProtect(p,bytes.size(),PAGE_EXECUTE_READWRITE,&old)) return false;
    std::memcpy(p,bytes.data(),bytes.size());
    FlushInstructionCache(GetCurrentProcess(),p,bytes.size());
    DWORD unused; VirtualProtect(p,bytes.size(),old,&unused);
    return true;
}
static void* ExecutableCopy(const std::vector<uint8_t>& bytes) {
    void* p=VirtualAlloc(nullptr,bytes.size(),MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE);
    if (!p) return nullptr;
    std::memcpy(p,bytes.data(),bytes.size());
    DWORD old;
    if (!VirtualProtect(p,bytes.size(),PAGE_EXECUTE_READ,&old)) { VirtualFree(p,0,MEM_RELEASE); return nullptr; }
    FlushInstructionCache(GetCurrentProcess(),p,bytes.size()); return p;
}
static bool Matches(const Patch& p) {
    return p.rva <= host->exeSize && p.before.size() <= host->exeSize-p.rva &&
        std::memcmp(host->exeBase+p.rva,p.before.data(),p.before.size())==0;
}
// Per-build patch sites. Every RVA belongs to exactly one executable, selected
// by PE timestamp + SizeOfImage + machine, and each site's bytes (plus the
// branches that consume the replaced comparisons) are still verified before any
// write. 1.1.1.10 SOVIET64.exe sites were found by comparing every hooked
// function against 1.1.1.9; SOVIET.exe (a separate VS2012-built 64-bit
// executable in the same Steam build) by matching each function's fields,
// constants, callers and callees, then comparing behavior. See IMPLEMENTATION.md.
using Bytes = std::vector<uint8_t>;
struct Build {
    const char* game; uint32_t timestamp, imageSize;
    size_t track, access, alternate, special; uint8_t siteReg[4]; // register holding the road at each comparison
    uint8_t branches[4][2];                       // conditional jumps right after each comparison
    size_t routeSpeed, vehicleSpeed; Bytes routeEntry, vehicleEntry; // complete, position-independent instructions
    size_t walkTiming, walkRoute, resolver, regenCmp, regenGuard;
    uint8_t walkTimingCall[5], walkRouteCall[5], regenCmpBytes[7], regenJge[6], regenJne[6];
    size_t evaluator; // test fixtures only: primary road/walk route evaluator
    size_t setRange, setMaxSpeed, setReach; // test fixtures only: route-settings field offsets
    bool legacy;
};
static const Bytes entry64Route={0x48,0x89,0x5c,0x24,8,0x57,0x48,0x83,0xec,0x30,0x41,0x0f,0xb6,0xf9};
static const Bytes entry64Vehicle={0x48,0x89,0x5c,0x24,8,0x57,0x48,0x83,0xec,0x50,0x4d,0x63,0xd8,0x41,0x0f,0xb6,0xf9};
static const Build builds[]={
    {"1.1.1.9",0x6a3eb6ad,0xa9d000,
     0x57969b,0x5796b0,0x57a1d7,0x57aaa1,{RegRbx,RegRbx,RegRbx,RegRdi},{{0x74,0x06},{0x74,0x9e},{0x75,0x56},{0x74,0xd9}},
     0x3bd3f0,0x3bd5f0,entry64Route,entry64Vehicle,
     0x12bdda,0x579a51,0x3bcf50,0x438406,0x438413,
     {0xe8,0x71,0x11,0x29,0},{0xe8,0xfa,0x34,0xe4,0xff},{0x83,0x3d,0x2f,0x18,0x5b,0,0x6e},
     {0x0f,0x8d,0x1e,2,0,0},{0x0f,0x85,0x16,2,0,0},
     0x579610,0x24,0x2c,0x3c,true},
    {"1.1.1.10",0x6a8d4087,0xa9d000,
     0x57962b,0x579640,0x57a167,0x57aa31,{RegRbx,RegRbx,RegRbx,RegRdi},{{0x74,0x06},{0x74,0x9e},{0x75,0x56},{0x74,0xd9}},
     0x3bd330,0x3bd530,entry64Route,entry64Vehicle,
     0x12bdda,0x5799e1,0x3bce90,0x438396,0x4383a3,
     {0xe8,0xb1,0x10,0x29,0},{0xe8,0xaa,0x34,0xe4,0xff},{0x83,0x3d,0x9f,0x18,0x5b,0,0x6e},
     {0x0f,0x8d,0x1e,2,0,0},{0x0f,0x85,0x16,2,0,0},
     0x5795a0,0x24,0x2c,0x3c,true},
    {"1.1.1.10 SOVIET.exe",0x6a8d4223,0xb10000,
     0x2da7fe,0x2da813,0x2db3c4,0x2dbbd1,{RegRbx,RegRbx,RegRbx,RegRsi},{{0x74,0x06},{0x74,0x9e},{0x75,0x46},{0x74,0xd9}},
     0x564ca0,0x564e90,
     {0x40,0x57,0x48,0x83,0xec,0x40,0x41,0x0f,0xb6,0xf9,0x4d,0x8b,0xd8,0x4c,0x8b,0xd2},
     {0x48,0x89,0x5c,0x24,8,0x57,0x48,0x83,0xec,0x60,0x0f,0x29,0x7c,0x24,0x40},
     0xacf64,0x2dabbd,0x564800,0x5e5ced,0x5e5cfa,
     {0xe8,0x97,0x78,0x4b,0},{0xe8,0x3e,0x9c,0x28,0},{0x83,0x3d,0xa8,0xde,0x4a,0,0x6e},
     {0x0f,0x8d,0x20,3,0,0},{0x0f,0x85,0x18,3,0,0},
     0x2da770,0x24,0x2c,0x3c,true},
    // Game 1.2.0.9 (Steam build 26898154, 25 Nov 2026). In SOVIET.exe the alternate
    // evaluator now holds the road in RDI. Route-settings fields from +0x24 moved by 4.
    {"1.2.0.9",0x6b05a574,0xae9000,
     0x59f9fb,0x59fa10,0x5a0541,0x5a0f91,{RegRbx,RegRbx,RegRbx,RegRdi},{{0x74,0x06},{0x74,0x9e},{0x75,0x56},{0x74,0xd9}},
     0x3dc450,0x3dc650,entry64Route,entry64Vehicle,
     0x14465a,0x59fdb1,0x3dbfb0,0x45ca64,0x45ca71,
     {0xe8,0x51,0x79,0x29,0},{0xe8,0xfa,0xc1,0xe3,0xff},{0x83,0x3d,0x99,0x72,0x5d,0,0x6e},
     {0x0f,0x8d,0x23,2,0,0},{0x0f,0x85,0x1b,2,0,0},
     0x59f970,0x28,0x30,0x40,false},
    {"1.2.0.9 SOVIET.exe",0x6b05aa52,0xb44000,
     0x2dfa6e,0x2dfa83,0x2e0638,0x2e0fb1,{RegRbx,RegRbx,RegRdi,RegRsi},{{0x74,0x06},{0x74,0x9e},{0x75,0x52},{0x74,0xd9}},
     0x572430,0x572620,
     {0x40,0x57,0x48,0x83,0xec,0x40,0x41,0x0f,0xb6,0xf9,0x4d,0x8b,0xd8,0x4c,0x8b,0xd2},
     {0x48,0x89,0x5c,0x24,8,0x57,0x48,0x83,0xec,0x60,0x0f,0x29,0x7c,0x24,0x40},
     0xaef74,0x2dfe2d,0x571f90,0x5f896c,0x5f8979,
     {0xe8,0x17,0x30,0x4c,0},{0xe8,0x5e,0x21,0x29,0},{0x83,0x3d,0x11,0xe3,0x4c,0,0x6e},
     {0x0f,0x8d,0x33,3,0,0},{0x0f,0x85,0x2b,3,0,0},
     0x2df9e0,0x28,0x30,0x40,false},
};
static const Build* build;
static const Build* DetectBuild() {
    if(!host->exeBase || host->exeSize<0x1000) return nullptr;
    auto dos=reinterpret_cast<const IMAGE_DOS_HEADER*>(host->exeBase);
    if(dos->e_magic!=IMAGE_DOS_SIGNATURE || dos->e_lfanew<0 ||
       static_cast<size_t>(dos->e_lfanew)>host->exeSize-sizeof(IMAGE_NT_HEADERS64)) return nullptr;
    auto nt=reinterpret_cast<const IMAGE_NT_HEADERS64*>(host->exeBase+dos->e_lfanew);
    if(nt->Signature!=IMAGE_NT_SIGNATURE || nt->FileHeader.Machine!=IMAGE_FILE_MACHINE_AMD64 ||
       nt->OptionalHeader.Magic!=IMAGE_NT_OPTIONAL_HDR64_MAGIC) return nullptr;
    for(const auto& b:builds)
        if(nt->FileHeader.TimeDateStamp==b.timestamp && nt->OptionalHeader.SizeOfImage==b.imageSize) return &b;
    return nullptr;
}
static bool SupportedImage() { build=DetectBuild(); return build!=nullptr; }
static Bytes CmpFinished(uint8_t roadReg) { // CMP byte [reg+141h],0
    return {0x80,static_cast<uint8_t>(0xb8|(roadReg&7)),0x41,1,0,0,0};
}
static std::vector<Patch> Sites() {
    return {
        {build->track,"route construction tracking",CmpFinished(build->siteReg[0]),{}},
        {build->access,"road route access",CmpFinished(build->siteReg[1]),{}},
        {build->alternate,"alternate route access",CmpFinished(build->siteReg[2]),{}},
        {build->special,"special route access",CmpFinished(build->siteReg[3]),{}},
        {build->routeSpeed,"route speed",build->routeEntry,{}},
        {build->vehicleSpeed,"vehicle speed",build->vehicleEntry,{}}
    };
}
// Replace a call to the infrastructure speed resolver. Its six arguments,
// shadow space and return address retain the native layout: this gateway
// tail-jumps to the original resolver rather than introducing another call.
// In particular R10/R11 are kept intact: the walking builder relies on them.
static Code WalkingGateway(bool rsi, uint8_t* resolver) {
    Code c; c.add({0x50,0x48,0x8b,static_cast<uint8_t>(rsi?0xc6:0xc3)});
    std::vector<size_t> skip;
    c.add({0x80,0xb8,0x41,1,0,0,0}); skip.push_back(c.branch(0x85));
    c.add({0x80,0xb8,0x40,1,0,0,0}); skip.push_back(c.branch(0x85));
    c.add({0x83,0xb8,0x2c,1,0,0,4}); skip.push_back(c.branch(0x85));
    c.add({0x83,0xb8,0x20,1,0,0,0xff}); skip.push_back(c.branch(0x8c));
    c.add({0x83,0xb8,0x20,1,0,0,2}); skip.push_back(c.branch(0x8f));
    c.add({0x48,0x8b,0x80,0x38,1,0,0,0x48,0x85,0xc0}); skip.push_back(c.branch(0x84));
    c.add({0x80,0xb8,0xa8,0x0e,0,0,0}); skip.push_back(c.branch(0x85));
    c.add({0xba,0xff,0xff,0xff,0xff,0x45,0x33,0xc0}); // level=-1, sublevel=0: native mud footpath
    size_t done=c.bytes.size(); c.add({0x58});
    for(size_t at:skip) c.resolve(at,done);
    AbsoluteJump(c.bytes,resolver);
    return c;
}
static bool PrepareCall(Patch& patch,const Code& code) {
    auto nearCode=host->allocNear(host->exeBase+patch.rva,code.bytes.size());
    if(!nearCode || !WriteBytes(nearCode,code.bytes)) return false;
    intptr_t delta=reinterpret_cast<intptr_t>(nearCode)-reinterpret_cast<intptr_t>(host->exeBase+patch.rva+5);
    if(delta<INT32_MIN || delta>INT32_MAX) return false;
    Code call;call.add({0xe8});call.dword(static_cast<int32_t>(delta));
    patch.after=call.bytes;patch.after.resize(patch.before.size(),0x90);return true;
}
static bool WalkingPluginHandlesRegen() {
    if (!GetModuleHandleA("walking.dll")) return false;
    return host->configInt("plugins\\walking.ini", "walking", "regen_on_load", 1) != 0;
}
static bool Install() {
    if(!SupportedImage()) { host->log("RoadworksTraffic: unsupported executable; no patches installed (supports 1.1.1.9, 1.1.1.10 and 1.2.0.9, SOVIET64.exe and SOVIET.exe, only)."); return false; }
    if (build->legacy && !allowLegacyBuilds) {
        host->log("RoadworksTraffic: legacy executable %s disabled by allow_legacy_game_builds.", build->game);
        return false;
    }
    auto patches=Sites();
    bool installRegen=pedestrians && rebuildWalking;
    bool deferredRegen=false;
    if(installRegen && WalkingPluginHandlesRegen()) {
        installRegen=false;
        deferredRegen=true;
    }
    if(pedestrians) {
        const auto& b=*build;
        patches.push_back({b.walkTiming,"walking connection timing",{b.walkTimingCall,b.walkTimingCall+5},{}});
        patches.push_back({b.walkRoute,"walking route cost",{b.walkRouteCall,b.walkRouteCall+5},{}});
        if(installRegen) {
            std::vector<uint8_t> raised(b.regenCmpBytes,b.regenCmpBytes+7); raised[6]=0x7f;
            patches.push_back({b.regenCmp,"walking cache regeneration",{b.regenCmpBytes,b.regenCmpBytes+7},raised});
            patches.push_back({b.regenGuard,"walking regeneration terrain guard",{0x84,0xc0},{0x30,0xc0}});
        }
    }
    // Accept an identical regeneration patch supplied by another plugin if it
    // already ran first; all unrelated hooks still require the original bytes.
    for(size_t n=8;n<patches.size();n++) {
        if(std::memcmp(host->exeBase+patches[n].rva,patches[n].after.data(),patches[n].after.size())==0)
            patches[n].before=patches[n].after;
    }
    // Validate all sites, including following conditional branches, before any write.
    for(const auto& p:patches) if(!Matches(p)) {
        host->log("RoadworksTraffic: %s signature mismatch at +%X; no patches installed.",p.name,(unsigned)p.rva); return false;
    }
    for(int n=0;n<4;n++) if(std::memcmp(host->exeBase+patches[n].rva+7,build->branches[n],2)) {
        host->log("RoadworksTraffic: routing branch mismatch; no patches installed."); return false;
    }
    if(installRegen) {
        if(std::memcmp(host->exeBase+build->regenCmp+7,build->regenJge,6) || std::memcmp(host->exeBase+build->regenGuard+2,build->regenJne,6)) {
            host->log("RoadworksTraffic: walking regeneration branch mismatch; inactive.");return false;
        }
    }
    std::vector<void*> owned;
    // Prepare every trampoline before installing any hook.
    for(int n=0;n<4;n++) {
        auto code=RoadPredicate(build->siteReg[n]);
        auto nearCode=host->allocNear(host->exeBase+patches[n].rva,code.bytes.size());
        if(!nearCode) goto fail;
        // Host owns allocNear allocations for process lifetime.
        if(!WriteBytes(nearCode,code.bytes)) goto fail;
        intptr_t delta=reinterpret_cast<intptr_t>(nearCode)-reinterpret_cast<intptr_t>(host->exeBase+patches[n].rva+5);
        if(delta<INT32_MIN || delta>INT32_MAX) goto fail;
        patches[n].after={0xe8}; int32_t rel=static_cast<int32_t>(delta);
        auto rp=reinterpret_cast<uint8_t*>(&rel);
        patches[n].after.insert(patches[n].after.end(),rp,rp+4);
        patches[n].after.insert(patches[n].after.end(),{0x90,0x90});
    }
    if(pedestrians) for(int n=6;n<8;n++) {
        if(!PrepareCall(patches[n],WalkingGateway(n==6,host->exeBase+build->resolver))) goto fail;
    }
    for(int n=4;n<6;n++) {
        auto trampoline=patches[n].before;
        AbsoluteJump(trampoline,host->exeBase+patches[n].rva+trampoline.size());
        void* entry=ExecutableCopy(trampoline);
        if(!entry) goto fail;
        owned.push_back(entry);
        if(n==4) originalRouteSpeed=reinterpret_cast<RouteSpeedFn>(entry);
        else originalVehicleSpeed=reinterpret_cast<VehicleSpeedFn>(entry);
        AbsoluteJump(patches[n].after,n==4?reinterpret_cast<void*>(&RouteSpeed):reinterpret_cast<void*>(&VehicleSpeed));
        patches[n].after.resize(patches[n].before.size(),0x90);
    }
    for(size_t n=0;n<patches.size();n++) {
        if(!Matches(patches[n]) || !WriteBytes(host->exeBase+patches[n].rva,patches[n].after)) {
            bool restored=true;
            for(size_t j=0;j<n;j++) restored=WriteBytes(host->exeBase+patches[j].rva,patches[j].before)&&restored;
            host->log("RoadworksTraffic: installation failed at %s; rollback %s.",patches[n].name,restored?"complete":"FAILED; exit game");
            // Never unload DLL/trampolines if rollback could have left a hook.
            if(!restored) return true;
            goto fail;
        }
    }
    host->log("RoadworksTraffic: WRSR %s; installed %u patches; roadworks %.0f km/h; footpaths %s; rebuild walking connections on load %s.",build->game,(unsigned)patches.size(),speedKmh,pedestrians?"native mud speed (50%)":"off",deferredRegen?"deferred to walking.dll":(installRegen?"on":"off"));
    return true;
fail:
    for(void* p:owned) VirtualFree(p,0,MEM_RELEASE);
    host->log("RoadworksTraffic: inactive; hook preparation/installation failed."); return false;
}
extern "C" __declspec(dllexport) unsigned TsmPluginApiVersion() { return TSM_API_VERSION; }
extern "C" __declspec(dllexport) int TsmPluginInit(const TsmHost* h,TsmPluginInfo* info) {
    if(!h || !info || h->apiVersion<4 || h->structSize<sizeof(TsmHost) || !h->log || !h->configInt || !h->allocNear) return 1;
    host=h; info->name="Roadworks Traffic"; info->version="0.3.1";
    if(!host->configInt(ini,section,"enabled",1)) return 1;
    int requested=host->configInt(ini,section,"speed_kmh",20);
    if(requested<1 || requested>60) { host->log("RoadworksTraffic: speed_kmh must be 1..60; inactive."); return 1; }
    speedKmh=static_cast<float>(requested);
    pedestrians=host->configInt(ini,section,"pedestrians",1)!=0;
    rebuildWalking=host->configInt(ini,section,"rebuild_walking_on_load",1)!=0;
    allowLegacyBuilds=host->configInt(ini,section,"allow_legacy_game_builds",1)!=0;
    const unsigned overrides = ReadSurfaceSpeeds();
    host->log("RoadworksTraffic: %u road-type speed overrides; default %.0f km/h.", overrides, speedKmh);
    return 0;
}
extern "C" __declspec(dllexport) int TsmPluginStart() { return host && Install()?0:1; }
#ifndef ROADWORKS_TEST
BOOL WINAPI DllMain(HINSTANCE,DWORD,LPVOID) { return TRUE; }
#endif
