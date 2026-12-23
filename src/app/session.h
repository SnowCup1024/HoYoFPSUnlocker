#pragma once
#include "../core/installations.h"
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
struct Unload { void operator()(HINSTANCE h) const { if(h) FreeLibrary(h); } };
using Library=std::unique_ptr<HINSTANCE__,Unload>;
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
    while (active() && !(window=gameWindow(pid))) {
        if (GetTickCount64()>deadline) return 5;
        Sleep(300);
    }
    if (!active()) return 0;
    auto dll=baseDir()/(info(g).series==Series::Genshin?L"GenshinImpact.FPSUnlocker.dll":L"PetitPlanet.FPSUnlocker.dll");
    Library library(LoadLibraryExW(dll.c_str(),nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32|LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR));
    if (!library) return 6;
    if (info(g).series==Series::Petit) {
        using Adapter=int(WINAPI*)(DWORD,Shared*,HANDLE);
        auto entry=reinterpret_cast<Adapter>(GetProcAddress(library.get(),"MaintainPetitFPS"));
        return entry?entry(pid,state,owner.get()):6;
    }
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
    if (!active()) return 0;
    return state->ready==1?0:3;
}
