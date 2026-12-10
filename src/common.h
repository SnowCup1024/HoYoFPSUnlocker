#pragma once
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
namespace fs = std::filesystem;
struct Close { void operator()(void* p) const { if (p && p != INVALID_HANDLE_VALUE) CloseHandle(p); } };
using Handle = std::unique_ptr<void, Close>;
struct Unmap { void operator()(void* p) const { if (p) UnmapViewOfFile(p); } };
using View = std::unique_ptr<void, Unmap>;
enum class Game { Genshin, Petit };
inline constexpr std::array games{Game::Genshin,Game::Petit};
inline const wchar_t* key(Game g) { return g == Game::Genshin ? L"genshinImpact" : L"petitplanet"; }
inline const wchar_t* title(Game g) { return g == Game::Genshin ? L"原神" : L"星布谷地"; }
inline bool same(const std::wstring& a,const std::wstring& b) { return _wcsicmp(a.c_str(), b.c_str()) == 0; }
inline bool gameFile(Game g, const fs::path& p) {
    auto name = p.filename().wstring();
    if (g == Game::Petit) return same(name,L"PetitPlanet.exe");
    return same(name,L"YuanShen.exe");
}
inline fs::path processPath(HANDLE process) {
    std::wstring path(32768,0);
    DWORD len = static_cast<DWORD>(path.size());
    if (!QueryFullProcessImageNameW(process,0,path.data(),&len)) return {};
    path.resize(len);
    return path;
}
inline fs::path baseDir() { return processPath(GetCurrentProcess()).parent_path(); }
inline std::wstring mapName(DWORD pid) { return L"Local\\HoYoFPSUnlocker.v1.session." + std::to_wstring(pid); }
// Only the controller changes fps and active. The adapter publishes readiness.
struct Shared { DWORD owner; volatile LONG fps, active, ready; };
inline bool validFps(Game g, int fps) { return fps >= (g == Game::Genshin ? 10 : 1) && fps <= 1000; }
inline bool alive(HANDLE h) { return h && WaitForSingleObject(h,0) == WAIT_TIMEOUT; }
