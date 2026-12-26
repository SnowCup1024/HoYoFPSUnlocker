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
enum class Language { Chinese, English };
enum class Game { Genshin, Petit, Honkai, GenshinGlobal, PetitGlobal, HonkaiGlobal, StarRail, StarRailGlobal };
enum class Series { Genshin, Petit, Honkai, StarRail };
struct GameInfo {
    Series series;
    bool global;
    const wchar_t* key;
    const wchar_t* business;
    const wchar_t* exe;
    const wchar_t* chinese;
    const wchar_t* english;
};
inline constexpr std::array games{Game::Genshin,Game::Petit,Game::Honkai,
                                  Game::GenshinGlobal,Game::PetitGlobal,Game::HonkaiGlobal,Game::StarRail,Game::StarRailGlobal};
inline constexpr std::array gameInfo{
    GameInfo{Series::Genshin,false,L"genshinImpact",L"hk4e_cn",L"YuanShen.exe",L"原神",L"Genshin Impact"},
    GameInfo{Series::Petit,false,L"petitplanet",L"hyg_cn",L"PetitPlanet.exe",L"星布谷地",L"Petit Planet"},
    GameInfo{Series::Honkai,false,L"honkaiImpact3rd",L"bh3_cn",L"BH3.exe",L"崩坏3",L"Honkai Impact 3rd"},
    GameInfo{Series::Genshin,true,L"genshinImpactGlobal",L"hk4e_global",L"GenshinImpact.exe",L"原神",L"Genshin Impact"},
    GameInfo{Series::Petit,true,L"petitplanetGlobal",L"hyg_global",L"PetitPlanet.exe",L"星布谷地",L"Petit Planet"},
    GameInfo{Series::Honkai,true,L"honkaiImpact3rdGlobal",L"bh3_global",L"BH3.exe",L"崩坏3",L"Honkai Impact 3rd"},
    GameInfo{Series::StarRail,false,L"honkaiStarRail",L"hkrpg_cn",L"StarRail.exe",L"崩坏：星穹铁道",L"Honkai: Star Rail"},
    GameInfo{Series::StarRail,true,L"honkaiStarRailGlobal",L"hkrpg_global",L"StarRail.exe",L"崩坏：星穹铁道",L"Honkai: Star Rail"}
};
inline constexpr const GameInfo& info(Game g) { return gameInfo[static_cast<size_t>(g)]; }
inline constexpr Game otherRegion(Game g) {
    constexpr std::array counterparts{Game::GenshinGlobal,Game::PetitGlobal,Game::HonkaiGlobal,
        Game::Genshin,Game::Petit,Game::Honkai,Game::StarRailGlobal,Game::StarRail};
    return counterparts[static_cast<size_t>(g)];
}
inline const wchar_t* key(Game g) { return info(g).key; }
inline const wchar_t* tr(Language lang,const wchar_t* zh,const wchar_t* en) {
    return lang==Language::English ? en : zh;
}
inline const wchar_t* clientTitle(Game game) {
    return info(game).global ? info(game).english : info(game).chinese;
}
inline std::wstring regionTitle(Game g,Language lang) {
    return std::wstring(clientTitle(g)) +
        (info(g).global ? tr(lang,L"（国际服）",L" (Global)") : tr(lang,L"（国服）",L" (Mainland China)"));
}
inline bool same(const std::wstring& a,const std::wstring& b) { return _wcsicmp(a.c_str(), b.c_str()) == 0; }
inline bool gameFile(Game g, const fs::path& p) {
    return same(p.filename().wstring(),info(g).exe);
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
// One controller timer signals one auto-reset event per active session.
// Missed ticks coalesce instead of queuing writes after a stall.
inline std::wstring tickName(DWORD pid) { return mapName(pid)+L".tick"; }
inline Handle openFpsTick(DWORD pid) {
    return Handle(OpenEventW(SYNCHRONIZE,FALSE,tickName(pid).c_str()));
}
inline bool waitFpsTick(HANDLE owner,HANDLE tick,HANDLE game=nullptr) {
    const HANDLE handles[]{owner,game ? game : tick,tick};
    const DWORD count=game ? 3 : 2;
    return WaitForMultipleObjects(count,handles,FALSE,INFINITE)==WAIT_OBJECT_0+count-1;
}
// Only the controller changes fps and active. The adapter publishes readiness.
struct Shared { DWORD owner; volatile LONG fps, active, ready; };
inline constexpr int minimumFps=60;
inline constexpr int maximumFps=480;
inline constexpr int fallbackFps=120;
inline constexpr std::array starRailFps{30,60,120};
inline constexpr bool isRegistryGame(Game game) {
    return info(game).series==Series::Honkai || info(game).series==Series::StarRail;
}
inline constexpr bool allowsRefreshRate(Game game) { return info(game).series!=Series::StarRail; }
inline constexpr int defaultFps(Game game) {
    return info(game).series==Series::Genshin || !allowsRefreshRate(game) ? fallbackFps : 0;
}
inline constexpr bool validFps(Game game,int fps) {
    if (!allowsRefreshRate(game)) return std::ranges::find(starRailFps,fps)!=starRailFps.end();
    return fps>=minimumFps && fps<=maximumFps;
}
inline constexpr int normalizeFps(Game game,int fps) {
    if (fps==0 && allowsRefreshRate(game)) return 0;
    if (!allowsRefreshRate(game)) return validFps(game,fps) ? fps : defaultFps(game);
    return std::clamp(fps,minimumFps,maximumFps);
}
inline bool alive(HANDLE h) { return h && WaitForSingleObject(h,0) == WAIT_TIMEOUT; }
