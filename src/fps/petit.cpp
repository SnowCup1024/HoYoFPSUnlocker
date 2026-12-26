#include "../core/common.h"
#include <tlhelp32.h>
#include <vector>
// PetitPlanet_fps_unlock, Service/MemoryService.cs (MIT). Runs in the controller or elevated helper.
namespace {
struct Module { uintptr_t base{}; size_t size{}; };
Module unityPlayer(DWORD pid, const fs::path& folder) {
    Handle snapshot(CreateToolhelp32Snapshot(TH32CS_SNAPMODULE,pid));
    MODULEENTRY32W item{sizeof(item)};
    if (snapshot.get()==INVALID_HANDLE_VALUE || !Module32FirstW(snapshot.get(),&item)) return {};
    do {
        if (same(item.szModule,L"UnityPlayer.dll") && same(item.szExePath,(folder/L"UnityPlayer.dll").wstring()))
            return {uintptr_t(item.modBaseAddr),item.modBaseSize};
    } while (Module32NextW(snapshot.get(),&item));
    return {};
}
bool read(HANDLE process,uintptr_t address,void* data,size_t size) {
    SIZE_T count{};
    return ReadProcessMemory(process,reinterpret_cast<void*>(address),data,size,&count) && count==size;
}
uintptr_t locate(HANDLE process,Module mod) {
    constexpr size_t chunk=1<<20;
    constexpr uint8_t middle[]{0x0f,0x5b,0xc9,0xf3,0x0f,0x59,0x0d};
    constexpr size_t patternLength=17;
    std::vector<uint8_t> data(chunk+patternLength-1);
    uintptr_t candidate{};
    auto end=mod.base+mod.size;
    for (auto cursor=mod.base; cursor<end;) {
        MEMORY_BASIC_INFORMATION m{};
        if (!VirtualQueryEx(process,reinterpret_cast<void*>(cursor),&m,sizeof(m))) break;
        auto next=std::min(end,uintptr_t(m.BaseAddress)+m.RegionSize);
        if (next<=cursor) break;
        if (m.State==MEM_COMMIT && (m.Protect & (PAGE_EXECUTE_READ|PAGE_EXECUTE_READWRITE|PAGE_EXECUTE_WRITECOPY)) && !(m.Protect&PAGE_GUARD)) {
            for (auto pos=cursor;pos<next;pos+=chunk) {
                auto size=std::min(data.size(),next-pos);
                if (!read(process,pos,data.data(),size)) continue;
                for (size_t i=0;i+patternLength<=size;++i) {
                    if (data[i]!=0x8b || data[i+1]!=5 || memcmp(data.data()+i+6,middle,sizeof(middle))) continue;
                    int32_t delta;
                    memcpy(&delta,data.data()+i+2,4);
                    auto target=pos+i+6+delta;
                    if (target<mod.base || target>end-4 || target%4) continue;
                    MEMORY_BASIC_INFORMATION field{};
                    if (!VirtualQueryEx(process,reinterpret_cast<void*>(target),&field,sizeof(field)) ||
                        field.State!=MEM_COMMIT || (field.Protect!=PAGE_READWRITE && field.Protect!=PAGE_WRITECOPY)) continue;
                    LONG current{};
                    if (!read(process,target,&current,4) || current < -1 || current>100000) continue;
                    if (candidate && candidate!=target) return 0;
                    candidate=target;
                }
            }
        }
        cursor=next;
    }
    return candidate;
}
}
int applyPetitFPS(DWORD pid,Shared* state,HANDLE owner) {
    Handle process(OpenProcess(PROCESS_QUERY_INFORMATION|PROCESS_VM_READ|PROCESS_VM_WRITE|PROCESS_VM_OPERATION|SYNCHRONIZE,FALSE,pid));
    if (!process) return 2;
    auto path=processPath(process.get());
    if (!gameFile(Game::Petit,path)) return 3;
    auto unity=unityPlayer(pid,path.parent_path());
    if (!unity.base) return 3;
    auto address=locate(process.get(),unity);
    if (!address) return 3;
    // The game can reset its limit after the window appears. Keep the launch target fixed.
    const LONG fps=state->fps;
    if (!validFps(Game::Petit,fps)) return 4;
    const HANDLE exits[]{process.get(),owner};
    while (state->active && alive(process.get()) && alive(owner)) {
        LONG current{};
        if (!read(process.get(),address,&current,4)) return 4;
        if (current!=fps) {
            SIZE_T written{};
            if (!WriteProcessMemory(process.get(),reinterpret_cast<void*>(address),&fps,4,&written) || written!=4) return 4;
        }
        if (!state->ready) InterlockedExchange(&state->ready,1);
        if (WaitForMultipleObjects(2,exits,FALSE,1000)!=WAIT_TIMEOUT) break;
    }
    return 0;
}
