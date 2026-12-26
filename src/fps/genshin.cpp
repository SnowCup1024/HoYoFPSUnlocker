#include "../core/common.h"
#include <span>
// Adapted from 34736384/genshin-fps-unlock, UnlockerStub/dllmain.cpp (MIT).
namespace {
volatile LONG running;
bool readable(const uint8_t* p, size_t bytes, bool writable=false) {
    MEMORY_BASIC_INFORMATION m{};
    if (!VirtualQuery(p,&m,sizeof(m)) || m.State != MEM_COMMIT || (m.Protect & (PAGE_NOACCESS|PAGE_GUARD))) return false;
    const auto offset = uintptr_t(p) - uintptr_t(m.BaseAddress);
    if (offset > m.RegionSize || bytes > m.RegionSize-offset) return false;
    return !writable || m.Protect == PAGE_READWRITE || m.Protect == PAGE_WRITECOPY ||
           m.Protect == PAGE_EXECUTE_READWRITE || m.Protect == PAGE_EXECUTE_WRITECOPY;
}
int32_t displacement(const uint8_t* p) { int32_t n; memcpy(&n,p,4); return n; }
LONG* frameLimit() {
    auto base = reinterpret_cast<uint8_t*>(GetModuleHandleW(nullptr));
    auto dos = reinterpret_cast<IMAGE_DOS_HEADER*>(base);
    auto nt = reinterpret_cast<IMAGE_NT_HEADERS*>(base + dos->e_lfanew);
    std::span sections(IMAGE_FIRST_SECTION(nt),nt->FileHeader.NumberOfSections);
    const uint8_t pattern[]{0xb9,0x3c,0,0,0,0xe8};
    for (auto& s : sections) {
        if (memcmp(s.Name,"il2cpp\0",7)) continue;
        auto first = base+s.VirtualAddress, end = first+s.Misc.VirtualSize;
        for (auto cursor=first; cursor < end;) {
            MEMORY_BASIC_INFORMATION region{};
            if (!VirtualQuery(cursor,&region,sizeof(region))) return nullptr;
            auto next = (std::min)(end,static_cast<uint8_t*>(region.BaseAddress)+region.RegionSize);
            if (next <= cursor) return nullptr;
            if (region.State != MEM_COMMIT || (region.Protect & (PAGE_NOACCESS|PAGE_GUARD))) { cursor=next; continue; }
            auto hit=std::search(cursor,next,std::begin(pattern),std::end(pattern));
            if (hit==next) { cursor=next; continue; }
            cursor=hit+1;
            auto rip=hit+5;
            if (!readable(rip,5)) continue;
            auto dest=reinterpret_cast<uint8_t*>(uintptr_t(rip)+5+displacement(rip+1));
            if (!readable(dest,5) || *dest!=0xe9) continue;
            for (int depth=0; depth<16 && readable(dest,6); ++depth) {
                if (*dest==0xe8 || *dest==0xe9) {
                    dest=reinterpret_cast<uint8_t*>(uintptr_t(dest)+5+displacement(dest+1));
                    continue;
                }
                // The expected setter stores ECX to a RIP-relative 32-bit integer.
                if (dest[0]!=0x89 || dest[1]!=0x0d) break;
                auto target=reinterpret_cast<uint8_t*>(uintptr_t(dest)+6+displacement(dest+2));
                if (uintptr_t(target)%4 || !readable(target,4,true)) break;
                auto value=reinterpret_cast<LONG*>(target);
                if (*value>=-1 && *value<=100000) return value;
                break;
            }
        }
    }
    return nullptr;
}
void maintain() {
    Handle mapping(OpenFileMappingW(FILE_MAP_WRITE|FILE_MAP_READ,FALSE,mapName(GetCurrentProcessId()).c_str()));
    if (!mapping) return;
    View view(MapViewOfFile(mapping.get(),FILE_MAP_WRITE|FILE_MAP_READ,0,0,sizeof(Shared)));
    if (!view) return;
    auto& s=*static_cast<Shared*>(view.get());
    Handle owner(OpenProcess(SYNCHRONIZE,FALSE,s.owner));
    if (!alive(owner.get()) || !s.active || s.ready!=0) return;
    auto tick=openFpsTick(GetCurrentProcessId());
    auto limit=tick ? frameLimit() : nullptr;
    if (!limit) { InterlockedExchange(&s.ready,-1); return; }
    const LONG fps=s.fps;
    if (!s.active || !alive(owner.get()) || !validFps(Game::Genshin,fps)) return;
    do {
        if (!s.active) break;
        if (*limit!=fps) InterlockedExchange(limit,fps);
        if (!s.ready) InterlockedExchange(&s.ready,1);
    } while (waitFpsTick(owner.get(),tick.get()));
}
DWORD WINAPI worker(void* module) {
    try { maintain(); } catch (...) {}
    FreeLibraryAndExitThread(static_cast<HMODULE>(module),0);
}
}
extern "C" __declspec(dllexport) LRESULT CALLBACK FpsHook(int code, WPARAM wp, LPARAM lp) {
    if (code>=0 && InterlockedCompareExchange(&running,1,0)==0) {
        HMODULE module{};
        const auto image=processPath(GetCurrentProcess());
        if ((gameFile(Game::Genshin,image) || gameFile(Game::GenshinGlobal,image)) &&
            GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,reinterpret_cast<LPCWSTR>(&worker),&module)) {
            Handle thread(CreateThread(nullptr,0,worker,module,0,nullptr));
            if (!thread) { FreeLibrary(module); InterlockedExchange(&running,0); }
        } else InterlockedExchange(&running,0);
    }
    return CallNextHookEx(nullptr,code,wp,lp);
}
