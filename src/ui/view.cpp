#include "settings.h"
#include "../fps/display.h"

void SettingsWindow::updateGameTitle(size_t row) {
    const auto game = gameAt(row);
    std::wstring title = clientTitle(game);
    if (compatibilityActive[size_t(game)]) title += L"   60 FPS · BetterGI";
    set(control(row, IDC_GAME_NAME), title);
}

void SettingsWindow::setCompatibilityActive(Game game, bool active) {
    compatibilityActive[size_t(game)] = active;
    if (dialog && !preview)
        for (size_t row = 0; row < visible.size(); ++row)
            if (gameAt(row) == game) updateGameTitle(row);
}

void SettingsWindow::feedback(const std::wstring& message, FeedbackKind kind) {
    feedbackMessage = message;
    feedbackKind = kind;
    feedbackUntil = GetTickCount64() + (kind == FeedbackKind::Error ? 8000 : 4000);
    if (dialog) {
        SetTimer(dialog, 1, kind == FeedbackKind::Error ? 8000 : 4000, nullptr);
        refreshFooter();
    }
}

void SettingsWindow::refreshFooter() {
    if (!dialog || review) return;
    std::wstring value;
    FeedbackKind kind = FeedbackKind::Hint;
    if (!feedbackMessage.empty() && GetTickCount64() < feedbackUntil) {
        value = feedbackMessage;
        kind = feedbackKind;
    } else {
        feedbackMessage.clear();
    }
    shownFeedbackKind = kind;
    set(IDC_FEEDBACK, value);
    show(IDC_FEEDBACK,!value.empty());
    show(IDC_CONFIGURE,value.empty());
    if (auto field = GetDlgItem(dialog, IDC_FEEDBACK))
        InvalidateRect(field, nullptr, TRUE);
}

COLORREF SettingsWindow::feedbackColor() const {
    switch (shownFeedbackKind) {
    case FeedbackKind::Success: return palette.success;
    case FeedbackKind::Warning: return palette.warning;
    case FeedbackKind::Error: return palette.danger;
    case FeedbackKind::Info:
    case FeedbackKind::Hint:
    default: return palette.textSecondary;
    }
}

void SettingsWindow::localize() {
    set(IDC_LANGUAGE_ZH, L"简体中文");
    set(IDC_LANGUAGE_EN, L"English");
    set(IDC_REGION_CN, label(L"国服", L"CN"));
    set(IDC_REGION_GLOBAL, label(L"国际服", L"Global"));
    set(IDC_EMPTY_TITLE, region
        ? label(L"未检测到已安装的国际服游戏", L"No installed global games found")
        : label(L"未检测到已安装的国服游戏", L"No installed mainland China games found"));
    set(IDC_EMPTY_RESCAN, label(L"重新检测", L"Rescan"));
    set(IDC_EMPTY_LOCATE, label(L"选择游戏程序…", L"Locate game…"));
    set(IDC_CONFIGURE,label(L"自动配置",L"Auto setup"));
    set(IDC_RESCAN, label(L"重新检测", L"Rescan"));
    set(IDC_LOCATE, label(L"选择游戏…", L"Locate…"));
    for (size_t row = 0; row < rows.size(); ++row) {
        SendMessageW(control(row, IDC_GAME_LAUNCH), WM_SETTEXT, 0,
            reinterpret_cast<LPARAM>(label(L"启动游戏", L"Launch")));
        SendMessageW(control(row, IDC_GAME_MORE), WM_SETTEXT, 0,
            reinterpret_cast<LPARAM>(label(L"更多", L"More")));
        SendMessageW(control(row, IDC_GAME_TOGGLE_LABEL), WM_SETTEXT, 0,
            reinterpret_cast<LPARAM>(label(L"跟随刷新率", L"Follow refresh rate")));
    }
}

void SettingsWindow::render() {
    if (!dialog) return;
    if (review) {
        layout();
        RedrawWindow(dialog,nullptr,nullptr,RDW_INVALIDATE | RDW_ALLCHILDREN);
        return;
    }
    for (int id : {IDC_REVIEW_TITLE,IDC_REVIEW_BODY,IDC_BACK,IDC_CONFIRM}) show(id,false);
    rendering = true;
    visible.clear();
    for (auto game : Config::profileOrder)
        if (info(game).global == bool(region) && profiles[size_t(game)].installed)
            visible.push_back(game);
    localize();
    int hz = monitorHz(MonitorFromWindow(dialog, MONITOR_DEFAULTTONEAREST));
    if (hz < 2 || hz > 1000) hz = 60;
    for (size_t row = 0; row < rows.size(); ++row) {
        if (row >= visible.size()) {
            fpsFieldVisible[row] = false;
            continue;
        }
        const auto game = gameAt(row);
        const auto& profile = profiles[size_t(game)];
        show(rows[row] + IDC_GAME_NAME, true);
        show(rows[row] + IDC_GAME_PATH, true);
        updateGameTitle(row);
        ensureIcon(game, profile.path);
        if (isRegistryGame(game)) {
            readRegistryControls(row);
            continue;
        }
        set(control(row, IDC_GAME_PATH), profile.path);
        updateFpsControls(row);
        const auto target=std::clamp(hz,minimumFps,maximumFps);
        set(control(row, IDC_GAME_HINT), std::to_wstring(target) + L" FPS");
        SendMessageW(control(row, IDC_GAME_AUTO), BM_SETCHECK,
            profile.follow ? BST_CHECKED : BST_UNCHECKED, 0);
    }
    const bool empty = visible.empty();
    show(IDC_EMPTY_TITLE, empty);
    show(IDC_EMPTY_RESCAN, empty);
    show(IDC_EMPTY_LOCATE, empty);
    show(IDC_RESCAN, !empty);
    show(IDC_LOCATE, !empty);
    layout();
    refreshFooter();
    rendering = false;
    RedrawWindow(dialog, nullptr, nullptr,
        RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
}
