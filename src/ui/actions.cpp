#include "settings.h"
#include "../app/session.h"
#include "../core/shortcuts.h"

void SettingsWindow::openLocation(size_t row) {
    const auto game=gameAt(row);
    const bool registry=isRegistryGame(game);
    const auto& path=profiles[size_t(game)].path;
    if (!registry && path.empty()) return;
    if (preview) {
        feedback(label(L"预览模式不会打开外部窗口。",L"Preview does not open external windows."),FeedbackKind::Info);
        return;
    }
    if (!registry) {
        PIDLIST_ABSOLUTE item{};
        if (SUCCEEDED(SHParseDisplayName(path.c_str(),nullptr,&item,0,nullptr))) {
            const auto result=SHOpenFolderAndSelectItems(item,0,nullptr,0);
            CoTaskMemFree(item);
            if (SUCCEEDED(result)) return;
        }
        feedback(label(L"无法定位游戏程序。",L"Could not locate the game executable."),FeedbackKind::Error);
        return;
    }

    const auto branch=graphicsRegistryPaths(game).primary;
    HKEY keyHandle{};
    if (RegOpenKeyExW(installations,branch.c_str(),0,KEY_QUERY_VALUE,&keyHandle)!=ERROR_SUCCESS) {
        feedback(label(L"注册表项不存在或无法访问。",L"Registry key missing or inaccessible."),FeedbackKind::Warning);
        return;
    }
    RegCloseKey(keyHandle);
    // Regedit reads LastKey when starting a new instance.
    const auto location=L"HKEY_CURRENT_USER\\"+branch;
    wchar_t windows[MAX_PATH]{};
    const auto length=GetSystemWindowsDirectoryW(windows,MAX_PATH);
    if (length && length<MAX_PATH && RegSetKeyValueW(HKEY_CURRENT_USER,
            L"Software\\Microsoft\\Windows\\CurrentVersion\\Applets\\Regedit",L"LastKey",REG_SZ,
            location.c_str(),DWORD((location.size()+1)*sizeof(wchar_t)))==ERROR_SUCCESS) {
        try {
            execute(fs::path(windows)/L"regedit.exe",L"/m");
            return;
        } catch (const std::system_error& error) {
            if (error.code().value()==ERROR_CANCELLED) return;
            log.write("无法打开注册表编辑器",error.code().value());
        }
    }
    feedback(label(L"无法打开注册表编辑器。",L"Could not open Registry Editor."),FeedbackKind::Error);
}

void SettingsWindow::showMore(size_t row) {
    const auto game = gameAt(row);
    if (isRegistryGame(game)) return;
    HMENU menu = CreatePopupMenu();
    if (!menu) return;
    AppendMenuW(menu, MF_STRING, 1, label(L"更换路径…", L"Change path…"));
    AppendMenuW(menu, MF_STRING, 2, label(L"创建桌面快捷方式", L"Create desktop shortcut"));
    if (info(game).series == Series::Genshin) {
        AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
        AppendMenuW(menu, MF_STRING | (profiles[size_t(game)].betterGI ? MF_CHECKED : MF_UNCHECKED),
            3, label(L"BetterGI 兼容模式", L"BetterGI compatibility mode"));
    }
    RECT anchor{};
    GetWindowRect(control(row, IDC_GAME_MORE), &anchor);
    const auto command = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTALIGN | TPM_RIGHTBUTTON,
        anchor.right, anchor.bottom, 0, dialog, nullptr);
    DestroyMenu(menu);
    if (row >= visible.size() || gameAt(row) != game) return;
    if (command == 1) browse(game);
    if (command == 2) apply(row, true);
    if (command == 3) {
        auto next = profiles[size_t(game)];
        next.betterGI = !next.betterGI;
        updateProfile(game, next);
    }
}

void SettingsWindow::apply(size_t row, bool createLink) {
    if (preview) {
        feedback(createLink ? label(L"已模拟创建快捷方式。",L"Simulated shortcut creation.")
                            : label(L"已模拟启动游戏。",L"Simulated game launch."), FeedbackKind::Info);
        return;
    }
    const auto game = gameAt(row);
    const bool registry=isRegistryGame(game);
    if (registry && createLink) return;
    const auto path=registry ? discover(game,installations) : fs::path(profiles[size_t(game)].path);
    if (!supportedInstallation(game, path, installations)) {
        feedback(regionTitle(game, lang) + label(
            L"的安装路径无法验证。", L": installation could not be verified."), FeedbackKind::Error);
        return;
    }
    if (registry) {
        execute(path);
        feedback(label(L"已打开游戏程序。",L"Game executable launched."),FeedbackKind::Success);
    } else if (createLink) {
        const auto started = GetTickCount64();
        PWSTR raw{};
        winrt::check_hresult(SHGetKnownFolderPath(FOLDERID_Desktop, 0, nullptr, &raw));
        std::unique_ptr<wchar_t, decltype(&CoTaskMemFree)> desktop(raw, CoTaskMemFree);
        shortcut(desktop.get(), processPath(GetCurrentProcess()), game, path);
        log.write("创建快捷方式及通知资源管理器耗时（毫秒）",
            static_cast<unsigned long>(GetTickCount64() - started));
        feedback(label(L"桌面快捷方式已创建。", L"Desktop shortcut created."), FeedbackKind::Success);
    } else {
        if (owner) PostMessageW(owner, WM_COMMAND,
            firstLaunchCommand + static_cast<UINT>(game), 0);
        feedback(label(L"已发送启动请求。", L"Launch requested."), FeedbackKind::Success);
    }
}

void SettingsWindow::browse(std::optional<Game> game) {
    if (game && isRegistryGame(*game)) return;
    Microsoft::WRL::ComPtr<IFileOpenDialog> picker;
    winrt::check_hresult(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER,
        IID_PPV_ARGS(&picker)));
    const auto pattern = game ? info(*game).exe : L"*.exe";
    const COMDLG_FILTERSPEC filter{game ? info(*game).exe : label(L"游戏程序", L"Game executables"),
        pattern};
    winrt::check_hresult(picker->SetFileTypes(1, &filter));
    winrt::check_hresult(picker->SetOptions(FOS_FORCEFILESYSTEM | FOS_DONTADDTORECENT | FOS_FILEMUSTEXIST | FOS_PATHMUSTEXIST));
    winrt::check_hresult(picker->SetTitle(label(L"选择游戏程序", L"Select the game executable")));
    if (game && !preview) {
        const auto folder = fs::path(profiles[size_t(*game)].path).parent_path();
        Microsoft::WRL::ComPtr<IShellItem> initial;
        if (SUCCEEDED(SHCreateItemFromParsingName(folder.c_str(), nullptr, IID_PPV_ARGS(&initial))))
            picker->SetFolder(initial.Get());
    }
    auto result = picker->Show(dialog);
    if (result == HRESULT_FROM_WIN32(ERROR_CANCELLED)) return;
    winrt::check_hresult(result);
    Microsoft::WRL::ComPtr<IShellItem> item;
    winrt::check_hresult(picker->GetResult(&item));
    PWSTR raw{};
    winrt::check_hresult(item->GetDisplayName(SIGDN_FILESYSPATH, &raw));
    std::unique_ptr<wchar_t, decltype(&CoTaskMemFree)> value(raw, CoTaskMemFree);
    auto path = fs::path(value.get()).lexically_normal().make_preferred();
    if (!game) {
        for (auto candidate : games) {
            if (!isRegistryGame(candidate) && info(candidate).global == bool(region) &&
                (preview ? same(path.filename().wstring(),info(candidate).exe) : supportedInstallation(candidate, path, installations))) {
                game = candidate;
                break;
            }
        }
    }
    if (!game || (!preview && !supportedInstallation(*game, path, installations))) {
        feedback(label(L"无法确认这是此地区支持的游戏程序。",
                       L"This executable could not be verified for the selected region."),
            FeedbackKind::Error);
        return;
    }
    auto next = profiles[size_t(*game)];
    next.path = path.wstring();
    next.installed = true;
    if (!updateProfile(*game,std::move(next))) return;
    render();
    feedback(label(L"已更新游戏路径。", L"Game path updated."), FeedbackKind::Success);
}
