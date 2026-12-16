#include "settings.h"

void SettingsWindow::reviewAutoSetup() {
    std::wstring setupDetails=label(
        L"检测两个区服的《原神》和《星布谷地》，更新安装路径并创建桌面快捷方式。\n已有同名快捷方式时会追加序号。\n\n默认配置（保留已有帧率设置）",
        L"Detect Genshin Impact and Petit Planet in both regions, update paths and create desktop shortcuts.\nDuplicate names will be numbered.\n\nDefaults (existing FPS settings are kept)");
    for (auto game : {Game::Genshin,Game::Petit}) {
        const auto& spec=info(game);
        const int fps=defaultFps(game);
        setupDetails+=L"\n\n"+std::wstring(label(spec.chinese,spec.english))
            +label(L"（",L" (")+label(spec.english,spec.chinese)+label(L"）",L")");
        setupDetails+=label(L"\nFPS：",L"\nFPS: ");
        setupDetails+=fps ? std::to_wstring(fps) : label(L"跟随屏幕刷新率",L"Match display refresh rate");
    }
    beginReview(label(L"自动配置",L"Auto setup"),setupDetails);
}

void SettingsWindow::beginReview(const wchar_t* titleText, const std::wstring& body,
    std::optional<RegistryChange> change) {
    review=Review{std::move(change),scrollOffset};
    scrollOffset=0;
    for (HWND child=GetWindow(dialog,GW_CHILD); child; child=GetWindow(child,GW_HWNDNEXT))
        ShowWindow(child,SW_HIDE);
    set(IDC_REVIEW_TITLE,titleText);
    set(IDC_REVIEW_BODY,body);
    set(IDC_BACK,label(L"取消",L"Cancel"));
    set(IDC_CONFIRM,preview ? label(L"模拟确认",L"Simulate") : label(L"确认",L"Confirm"));
    render();
    SetFocus(GetDlgItem(dialog,IDC_BACK));
}

void SettingsWindow::finishReview(bool confirmed) {
    const auto pending=std::move(*review);
    review.reset();
    scrollOffset=pending.previousScroll;
    render();
    if (pending.change) {
        const auto& change=*pending.change;
        SetFocus(control(change.row,IDC_GAME_LAUNCH));
        if (confirmed) {
            commitRegistry(change);
            if (preview) readRegistryControls(change.row);
        }
        return;
    }
    focusFirstControl();
    if (!confirmed) return;
    if (preview) {
        feedback(label(L"已模拟自动配置。",L"Simulated auto setup."),FeedbackKind::Info);
        return;
    }
    if (!configureAll) return;
    const int result=configureAll();
    readProfiles();
    scan();
    render();
    if (owner) PostMessageW(owner,configChangedMessage,0,0);
    if (!result) feedback(label(L"已自动配置并创建快捷方式。",L"Setup completed and shortcuts created."),FeedbackKind::Success);
    else if (result==3) feedback(label(L"未检测到已安装的《原神》或《星布谷地》。",L"No installations of Genshin Impact or Petit Planet found."),FeedbackKind::Warning);
    else feedback(label(L"快捷方式创建失败，请查看日志。",L"Shortcut creation failed. Check the log."),FeedbackKind::Error);
}
