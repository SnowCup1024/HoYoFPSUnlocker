#pragma once
#include "../core/config.h"
#include <tlhelp32.h>

inline bool betterGiRunning() {
    Handle snapshot(CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0));
    PROCESSENTRY32W item{sizeof(item)};
    if (snapshot.get()!=INVALID_HANDLE_VALUE && Process32FirstW(snapshot.get(),&item)) {
        do {
            if (!_wcsicmp(item.szExeFile,L"BetterGI.exe")) return true;
        } while (Process32NextW(snapshot.get(),&item));
    }
    return false;
}

inline bool sameCaptureArea(const RECT& game,const RECT& mask) {
    constexpr int tolerance=8;
    return game.right>game.left && game.bottom>game.top &&
        abs(game.left-mask.left)<=tolerance && abs(game.top-mask.top)<=tolerance &&
        abs(game.right-mask.right)<=tolerance && abs(game.bottom-mask.bottom)<=tolerance;
}

// BetterGI hides the same MaskWindow on focus loss and on capture stop.
// Only a positive match is useful. Never infer a frame rate change from hiding.
inline bool betterGiMask(HWND game) {
    struct Search { RECT bounds{}; bool found=false; } search;
    if (!game || IsIconic(game) || !GetClientRect(game,&search.bounds)) return false;
    POINT origin{};
    if (!ClientToScreen(game,&origin)) return false;
    OffsetRect(&search.bounds,origin.x,origin.y);
    EnumWindows([](HWND hwnd,LPARAM data)->BOOL {
        auto& match=*reinterpret_cast<Search*>(data);
        RECT area{};
        if (!IsWindowVisible(hwnd) || !GetWindowRect(hwnd,&area) || !sameCaptureArea(match.bounds,area)) return TRUE;
        DWORD pid{};
        GetWindowThreadProcessId(hwnd,&pid);
        if (!pid || pid==GetCurrentProcessId()) return TRUE;
        wchar_t title[32]{};
        if (!GetWindowTextW(hwnd,title,32) || wcscmp(title,L"MaskWindow")) return TRUE;
        Handle process(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid));
        wchar_t path[MAX_PATH*4]{};
        DWORD size=DWORD(std::size(path));
        if (!process || !QueryFullProcessImageNameW(process.get(),0,path,&size)) return TRUE;
        const auto name=wcsrchr(path,L'\\');
        match.found=name && !_wcsicmp(name+1,L"BetterGI.exe");
        return !match.found;
    },reinterpret_cast<LPARAM>(&search));
    return search.found;
}

struct CaptureCheck {
    ULONGLONG deadline=0;
    bool compatible=false;
    bool warned=false;

    bool ready(ULONGLONG now,bool running,bool mask) {
        if (mask) compatible=true;
        if (compatible || !running) return true;
        if (!deadline) deadline=now+5000;
        return now>=deadline;
    }
    bool warnOnce(int target,bool mask) {
        if (warned || compatible || target<=60 || !mask) return false;
        warned=true;
        return true;
    }
};
