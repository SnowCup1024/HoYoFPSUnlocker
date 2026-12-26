#pragma once
#include "../core/installations.h"
#include "embedded.h"
#include <shellapi.h>
#include <tlhelp32.h>
constexpr DWORD accessToWatch=PROCESS_QUERY_LIMITED_INFORMATION|SYNCHRONIZE;
// Game resources can disappear before the process signals exit. Wait only on
// the adapter worker, including when the result came from an elevated helper.
inline int adapterResultAfterExitCheck(HANDLE process,int result) {
    if (!result) return 0;
    return WaitForSingleObject(process,1000)==WAIT_OBJECT_0 ? 0 : result;
}
inline Handle findRunning(Game g,const fs::path& expected,HANDLE snapshot) {
    PROCESSENTRY32W pe{sizeof(pe)};
    if (!snapshot || snapshot==INVALID_HANDLE_VALUE || !Process32FirstW(snapshot,&pe)) return {};
    do {
        if (_wcsicmp(info(g).exe,pe.szExeFile)) continue;
        Handle process(OpenProcess(accessToWatch,FALSE,pe.th32ProcessID));
        if (process && same(processPath(process.get()).wstring(),expected.wstring())) return process;
    } while (Process32NextW(snapshot,&pe));
    return {};
}
inline Handle findRunning(Game g,const fs::path& expected) {
    Handle snapshot(CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0));
    return findRunning(g,expected,snapshot.get());
}
inline Handle execute(const fs::path& exe,const std::wstring& args={},const wchar_t* verb=L"open") {
    auto folder=exe.parent_path().wstring();
    SHELLEXECUTEINFOW info{sizeof(info)};
    info.fMask=SEE_MASK_NOCLOSEPROCESS|SEE_MASK_NOASYNC|SEE_MASK_FLAG_NO_UI;
    info.lpFile=exe.c_str(); info.lpVerb=verb; info.lpParameters=args.empty()?nullptr:args.c_str();
    info.lpDirectory=folder.c_str(); info.nShow=SW_SHOWNORMAL;
    if (!ShellExecuteExW(&info)) throw std::system_error(int(GetLastError()),std::system_category());
    return Handle(info.hProcess);
}
inline bool elevated(HANDLE process) {
    HANDLE raw{};
    if (!OpenProcessToken(process,TOKEN_QUERY,&raw)) return true;
    Handle token(raw);
    TOKEN_ELEVATION level{};
    DWORD size{};
    return !GetTokenInformation(token.get(),TokenElevation,&level,sizeof(level),&size) || level.TokenIsElevated;
}
struct WindowSearch { DWORD pid; HWND window{}; };
inline HWND gameWindow(DWORD pid) {
    WindowSearch info{pid};
    EnumWindows([](HWND h,LPARAM param)->BOOL {
        auto& info=*reinterpret_cast<WindowSearch*>(param);
        DWORD pid{}; GetWindowThreadProcessId(h,&pid);
        if (pid==info.pid && IsWindowVisible(h)) {
            wchar_t cls[96]{};
            if (GetClassNameW(h,cls,96) && wcscmp(cls,L"UnityWndClass")==0) {
                info.window=h; return FALSE;
            }
        }
        return TRUE;
    },reinterpret_cast<LPARAM>(&info));
    return info.window;
}
// PetitPlanet_fps_unlock, Utility/ProcessUtils.cs (MIT). A usable DC is
// the upstream readiness heuristic, not proof that a frame was presented.
inline bool petitWindowDrawing(HWND window) {
    if (!window || !IsWindowVisible(window)) return false;
    RedrawWindow(window,nullptr,nullptr,RDW_INTERNALPAINT|RDW_NOERASE|RDW_UPDATENOW);
    UpdateWindow(window);
    auto dc=GetDC(window);
    if (!dc) return false;
    ReleaseDC(window,dc);
    return true;
}
struct Unload { void operator()(HINSTANCE h) const { if(h) FreeLibrary(h); } };
inline std::wstring stopName(DWORD pid) { return mapName(pid)+L".stop"; }
using Library=std::unique_ptr<HINSTANCE__,Unload>;
int applyPetitFPS(DWORD pid,Shared* state,HANDLE owner);
inline int runAdapter(Game g,DWORD pid,DWORD parent) {
    if (isRegistryGame(g)) return 2;
    Handle owner(OpenProcess(accessToWatch,FALSE,parent));
    Handle process(OpenProcess(accessToWatch,FALSE,pid));
    if (!owner || !process || !same(processPath(owner.get()).wstring(),processPath(GetCurrentProcess()).wstring()) ||
        !supportedInstallation(g,processPath(process.get()))) return 2;
    Handle mapping(OpenFileMappingW(FILE_MAP_WRITE|FILE_MAP_READ,FALSE,mapName(pid).c_str()));
    if (!mapping) return 2;
    View view(MapViewOfFile(mapping.get(),FILE_MAP_WRITE|FILE_MAP_READ,0,0,sizeof(Shared)));
    if (!view) return 2;
    auto state=static_cast<Shared*>(view.get());
    if (state->owner!=parent || !validFps(g,state->fps)) return 2;
    auto active=[&]{return state->active && alive(process.get()) && alive(owner.get());};
    HWND window{};
    auto deadline=GetTickCount64()+180000;
    if (info(g).series==Series::Petit) {
        const HANDLE exits[]{process.get(),owner.get()};
        while (active() && !petitWindowDrawing(gameWindow(pid))) {
            if (GetTickCount64()>=deadline) return 5;
            auto wait=WaitForMultipleObjects(2,exits,FALSE,1000);
            if (wait!=WAIT_TIMEOUT) return wait==WAIT_FAILED ? 2 : 0;
        }
        return active() ? applyPetitFPS(pid,state,owner.get()) : 0;
    }
    while (active() && !(window=gameWindow(pid))) {
        if (GetTickCount64()>deadline) return 5;
        Sleep(300);
    }
    if (!active()) return 0;
    Handle stop(OpenEventW(SYNCHRONIZE,FALSE,stopName(pid).c_str()));
    if (!stop) return 2;
    TemporaryComponent component;
    std::error_code ec;
    auto folder=fs::temp_directory_path(ec);
    if (ec || !component.prepare(folder,embeddedGenshin(GetModuleHandleW(nullptr)))) return 6;
    Library library(LoadLibraryExW(component.path.c_str(),nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32));
    if (!library) return 6;
    auto callback=reinterpret_cast<HOOKPROC>(GetProcAddress(library.get(),"FpsHook"));
    if (!callback) return 6;
    DWORD verifiedPid{};
    auto tid=GetWindowThreadProcessId(window,&verifiedPid);
    if (verifiedPid!=pid || !tid) return 2;
    HHOOK hook=SetWindowsHookExW(WH_GETMESSAGE,callback,library.get(),tid);
    if (!hook) return 2;
    PostThreadMessageW(tid,WM_NULL,0,0);
    deadline=GetTickCount64()+20000;
    while (active() && !state->ready && GetTickCount64()<deadline) {
        PostThreadMessageW(tid,WM_NULL,0,0);
        Sleep(200);
    }
    UnhookWindowsHookEx(hook);
    if (state->ready!=1) return active() ? 3 : 0;
    // The game holds its own module reference until the session ends.
    library.reset();
    const HANDLE exits[]{process.get(),owner.get(),stop.get()};
    WaitForMultipleObjects(3,exits,FALSE,INFINITE);
    return 0;
}
