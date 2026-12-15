#pragma once
#include "../core/installations.h"

constexpr UINT trayMessage=WM_APP+1, requestMessage=WM_APP+2, configChanged=WM_APP+3;
constexpr UINT editConfig=103,exitTool=104,openGame=110;

struct TrayModel {
    Language lang=Language::Chinese;
    std::array<Entry,games.size()> entries{};

    const wchar_t* label(const wchar_t* zh,const wchar_t* en) const { return tr(lang,zh,en); }

    bool load(const fs::path& file,HKEY installs) {
        entries={};
        try {
            const auto config=Config::load(file);
            lang=config.language();
            for (auto game:games) {
                if (isRegistryGame(game)) continue;
                try {
                    auto entry=config.get(game);
                    if (supportedInstallation(game,entry.path,installs))
                        entries[size_t(game)]=std::move(entry);
                } catch (...) {
                    // An invalid profile must not hide the other clients.
                }
            }
        } catch (...) { return false; }
        return std::ranges::any_of(entries,[](const Entry& entry){ return !entry.path.empty(); });
    }

    HMENU makeMenu() const {
        HMENU menu=CreatePopupMenu();
        if (!menu) return nullptr;
        for (auto game:games) {
            if (entries[size_t(game)].path.empty()) continue;
            std::wstring name=label(L"打开",L"Launch ");
            name+=clientTitle(game);
            AppendMenuW(menu,MF_STRING,openGame+static_cast<UINT>(game),name.c_str());
        }
        AppendMenuW(menu,MF_STRING,editConfig,label(L"设置",L"Settings"));
        AppendMenuW(menu,MF_STRING,exitTool,label(L"退出",L"Exit"));
        return menu;
    }
};
