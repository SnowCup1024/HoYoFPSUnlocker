#include "settings.h"
#include <commoncontrols.h>
#include <shlobj.h>
#include <shellapi.h>

void SettingsWindow::destroyBrushes() {
    for (HBRUSH* brush : {&pageBrush, &cardBrush, &fieldBrush}) {
        if (*brush) DeleteObject(*brush);
        *brush = nullptr;
    }
}

void SettingsWindow::createBrushes() {
    destroyBrushes();
    pageBrush = CreateSolidBrush(palette.page);
    cardBrush = CreateSolidBrush(palette.card);
    fieldBrush = CreateSolidBrush(palette.field);
}

void SettingsWindow::applyFonts() {
    auto setFont = [&](int id, HFONT font) {
        if (auto field = GetDlgItem(dialog, id)) SendMessageW(field, WM_SETFONT,
            reinterpret_cast<WPARAM>(font), TRUE);
    };
    setFont(IDC_LANGUAGE_ZH, fonts.body);
    setFont(IDC_LANGUAGE_EN, fonts.body);
    setFont(IDC_REGION_CN, fonts.body);
    setFont(IDC_REGION_GLOBAL, fonts.body);
    setFont(IDC_EMPTY_TITLE, fonts.heading);
    setFont(IDC_EMPTY_RESCAN, fonts.bodyStrong);
    setFont(IDC_EMPTY_LOCATE, fonts.bodyStrong);
    setFont(IDC_FEEDBACK, fonts.body);
    setFont(IDC_REVIEW_TITLE, fonts.heading);
    setFont(IDC_REVIEW_BODY, fonts.body);
    setFont(IDC_CONFIGURE, fonts.body);
    setFont(IDC_BACK, fonts.body);
    setFont(IDC_CONFIRM, fonts.bodyStrong);
    setFont(IDC_RESCAN, fonts.body);
    setFont(IDC_LOCATE, fonts.body);
    for (size_t r = 0; r < rows.size(); ++r) {
        setFont(rows[r] + IDC_GAME_NAME, fonts.heading);
        setFont(rows[r] + IDC_GAME_PATH, fonts.body);
        setFont(rows[r] + IDC_GAME_AUTO, fonts.body);
        setFont(rows[r] + IDC_GAME_FPS, fonts.heading);
        setFont(rows[r] + IDC_GAME_FPS_VALUE, fonts.heading);
        setFont(rows[r] + IDC_GAME_FPS_LABEL, fonts.body);
        setFont(rows[r] + IDC_GAME_LAUNCH, fonts.bodyStrong);
        setFont(rows[r] + IDC_GAME_MORE, fonts.body);
        setFont(rows[r] + IDC_GAME_FPS_MINUS, fonts.bodyStrong);
        setFont(rows[r] + IDC_GAME_FPS_PLUS, fonts.bodyStrong);
        setFont(rows[r] + IDC_GAME_HINT, fonts.body);
        setFont(rows[r] + IDC_GAME_TOGGLE_LABEL, fonts.body);
    }
}

void SettingsWindow::refreshTheme(bool recreateFonts) {
    palette = ui::makePalette(ui::systemHighContrast());
    if (recreateFonts) fonts.create(dpi, lang == Language::Chinese);
    createBrushes();
    if (dialog) ui::applyWindowFrame(dialog);
    applyFonts();
    if (dialog) RedrawWindow(dialog, nullptr, nullptr,
        RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
}

void SettingsWindow::destroyIcons() {
    for (auto& icon : icons) {
        if (icon) DestroyIcon(icon);
        icon = nullptr;
    }
    iconPaths = {};
}

void SettingsWindow::ensureIcon(Game game, const std::wstring& path) {
    if (preview) return;
    auto& cachedPath = iconPaths[size_t(game)];
    if (cachedPath == path) return;
    if (icons[size_t(game)]) DestroyIcon(icons[size_t(game)]);
    icons[size_t(game)] = nullptr;
    cachedPath = path;
    if (path.empty() || !fs::is_regular_file(path)) return;
    HICON icon = nullptr;
    IImageList* list = nullptr;
    if (SUCCEEDED(SHGetImageList(SHIL_JUMBO, IID_IImageList,
            reinterpret_cast<void**>(&list))) && list) {
        SHFILEINFOW info{};
        if (SHGetFileInfoW(path.c_str(), FILE_ATTRIBUTE_NORMAL, &info, sizeof(info),
                SHGFI_SYSICONINDEX | SHGFI_LARGEICON)) {
            list->GetIcon(info.iIcon, ILD_TRANSPARENT, &icon);
        }
        list->Release();
    }
    if (!icon) {
        SHFILEINFOW info{};
        if (SHGetFileInfoW(path.c_str(), FILE_ATTRIBUTE_NORMAL, &info, sizeof(info),
                SHGFI_ICON | SHGFI_LARGEICON)) {
            icon = info.hIcon;
        }
    }
    icons[size_t(game)] = icon;
}
