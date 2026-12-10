#pragma once
#include "config.h"
#include "display.h"
#include "log.h"
#include "settings_ids.h"
#include "theme.h"
#include <commctrl.h>
#include <shellapi.h>
#include <commoncontrols.h>
#include <optional>
#include <vector>

// The settings page is intentionally still a classic Win32 dialog with real
// child controls.  The modern look comes from owner-draw buttons, a painted
// card background and DirectWrite-quality typography supplied by GDI/GDI+.
class SettingsWindow {
    struct Draft {
        std::wstring path;
        std::wstring fps = L"120";
        bool follow = true;
        bool dirty = false;
        bool installed = false;
    };
    enum class FeedbackKind { Hint, Info, Success, Warning, Error };
    static constexpr std::array rows{IDC_ROW_1, IDC_ROW_2, IDC_ROW_3, IDC_ROW_4};
    static constexpr wchar_t kVersion[] = L"1.2.0";
    static constexpr int widthDip = 680;
    static constexpr int cardHeightDip = 104;
    static constexpr int cardGapDip = 8;
    static constexpr int marginDip = 24;
    static constexpr wchar_t hotProp[] = L"HoYoFPSUnlocker.Hot";
    HWND owner{};
    HWND dialog{};
    UINT dpi = 96;
    fs::path file;
    HKEY installations = HKEY_CURRENT_USER;
    RunLog& log;
    UINT firstLaunchCommand{};
    UINT configChangedMessage{};
    Language lang = Language::Chinese;
    unsigned region = 0;
    std::array<Draft, games.size()> drafts;
    std::vector<Game> visible;
    ui::Palette palette{};
    ui::Fonts fonts{};
    HBRUSH pageBrush{};
    HBRUSH cardBrush{};
    HBRUSH surfaceBrush{};
    HBRUSH fieldBrush{};
    std::array<HICON, games.size()> icons{};
    std::array<std::wstring, games.size()> iconPaths{};
    FeedbackKind feedbackKind = FeedbackKind::Hint;
    FeedbackKind shownFeedbackKind = FeedbackKind::Hint;
    std::wstring feedbackMessage;
    ULONGLONG feedbackUntil = 0;
    bool rendering = false;
    bool centered = false;
    int currentWidth = 0;
    int currentHeight = 0;
    RECT versionPill{};
    RECT langBox{};
    RECT regionBox{};
    RECT emptyArt{};
    std::array<RECT, rows.size()> cardRects{};
    std::array<RECT, rows.size()> iconRects{};
    std::array<RECT, rows.size()> fpsFieldRects{};
    std::array<bool, rows.size()> fpsFieldVisible{};
    int footerTop = 0;
    int scrollOffset = 0;
    int scrollLimit = 0;

    const wchar_t* label(const wchar_t* zh, const wchar_t* en) const {
        return tr(lang, zh, en);
    }
    int S(int value) const { return ui::dip(value, dpi); }
    Game gameAt(size_t row) const { return visible[row]; }
    HWND control(size_t row, int field) const {
        return GetDlgItem(dialog, rows[row] + field);
    }
    static std::wstring text(HWND field) {
        std::wstring value(size_t(GetWindowTextLengthW(field)) + 1, 0);
        value.resize(GetWindowTextW(field, value.data(), static_cast<int>(value.size())));
        return value;
    }
    static void set(HWND field, const std::wstring& value) {
        if (field) SetWindowTextW(field, value.c_str());
    }
    void set(int id, const std::wstring& value) { set(GetDlgItem(dialog, id), value); }
    void place(HWND field, int x, int y, int width, int height, bool show = true) const {
        if (!field) return;
        SetWindowPos(field, nullptr, x, y - scrollOffset, std::max(0, width), std::max(0, height),
            SWP_NOACTIVATE | SWP_NOZORDER | (show ? SWP_SHOWWINDOW : SWP_HIDEWINDOW));
    }
    void place(int id, int x, int y, int width, int height, bool show = true) const {
        place(GetDlgItem(dialog, id), x, y, width, height, show);
    }
    void show(int id, bool shown) const {
        ShowWindow(GetDlgItem(dialog, id), shown ? SW_SHOW : SW_HIDE);
    }
    int measure(const std::wstring& value, HFONT font) const {
        if (!dialog) return 0;
        HDC dc = GetDC(dialog);
        if (!dc) return 0;
        auto old = SelectObject(dc, font ? font : GetStockObject(DEFAULT_GUI_FONT));
        SIZE size{};
        GetTextExtentPoint32W(dc, value.c_str(), static_cast<int>(value.size()), &size);
        SelectObject(dc, old);
        ReleaseDC(dialog, dc);
        return size.cx;
    }
    bool dirty() const {
        return std::ranges::any_of(drafts, [](const Draft& d) { return d.installed && d.dirty; });
    }
    int countFor(bool global) const {
        return int(std::ranges::count_if(games, [&](Game game) {
            return info(game).global == global && drafts[size_t(game)].installed;
        }));
    }
    static bool isRowId(int id, size_t& row, int& field) {
        for (size_t r = 0; r < rows.size(); ++r) {
            const int offset = id - rows[r];
            if (offset >= 0 && offset <= IDC_GAME_FPS_CHOICE) {
                row = r;
                field = offset;
                return true;
            }
        }
        return false;
    }
    static bool isLinkStyle(int id) {
        size_t row{};
        int field{};
        return isRowId(id, row, field) && (field == IDC_GAME_BROWSE || field == IDC_GAME_LINK);
    }

    // ---------------------------------------------------------------- theme
    void destroyBrushes() {
        for (HBRUSH* brush : {&pageBrush, &cardBrush, &surfaceBrush, &fieldBrush}) {
            if (*brush) DeleteObject(*brush);
            *brush = nullptr;
        }
    }
    void createBrushes() {
        destroyBrushes();
        pageBrush = CreateSolidBrush(palette.page);
        cardBrush = CreateSolidBrush(palette.card);
        surfaceBrush = CreateSolidBrush(palette.surface2);
        fieldBrush = CreateSolidBrush(palette.field);
    }
    void applyFonts() {
        auto setFont = [&](int id, HFONT font) {
            if (auto field = GetDlgItem(dialog, id)) SendMessageW(field, WM_SETFONT,
                reinterpret_cast<WPARAM>(font), TRUE);
        };
        setFont(IDC_TITLE, fonts.title);
        setFont(IDC_LANGUAGE_ZH, fonts.buttonSmall);
        setFont(IDC_LANGUAGE_EN, fonts.buttonSmall);
        setFont(IDC_REGION_CN, fonts.buttonSmall);
        setFont(IDC_REGION_GLOBAL, fonts.buttonSmall);
        setFont(IDC_EMPTY_TITLE, fonts.emptyTitle);
        setFont(IDC_EMPTY_RESCAN, fonts.button);
        setFont(IDC_EMPTY_LOCATE, fonts.button);
        setFont(IDC_FEEDBACK, fonts.body);
        setFont(IDC_RESCAN, fonts.buttonSmall);
        setFont(IDC_LOCATE, fonts.buttonSmall);
        setFont(IDC_SAVE, fonts.button);
        for (size_t r = 0; r < rows.size(); ++r) {
            setFont(rows[r] + IDC_GAME_NAME, fonts.cardTitle);
            setFont(rows[r] + IDC_GAME_PATH, fonts.smallFont);
            setFont(rows[r] + IDC_GAME_BROWSE, fonts.buttonSmall);
            setFont(rows[r] + IDC_GAME_AUTO, fonts.body);
            setFont(rows[r] + IDC_GAME_FPS, fonts.fps);
            setFont(rows[r] + IDC_GAME_FPS_CHOICE, fonts.body);
            setFont(rows[r] + IDC_GAME_FPS_LABEL, fonts.smallStrongFont);
            setFont(rows[r] + IDC_GAME_LAUNCH, fonts.button);
            setFont(rows[r] + IDC_GAME_LINK, fonts.buttonSmall);
            setFont(rows[r] + IDC_GAME_STATUS, fonts.smallFont);
            setFont(rows[r] + IDC_GAME_FPS_MINUS, fonts.bodyStrong);
            setFont(rows[r] + IDC_GAME_FPS_PLUS, fonts.bodyStrong);
            setFont(rows[r] + IDC_GAME_HINT, fonts.smallFont);
            setFont(rows[r] + IDC_GAME_TOGGLE_LABEL, fonts.body);
        }
    }
    void refreshTheme(bool recreateFonts) {
        palette = ui::makePalette(ui::systemHighContrast());
        if (recreateFonts) fonts.create(dpi, lang == Language::Chinese);
        createBrushes();
        if (dialog) ui::applyWindowFrame(dialog);
        applyFonts();
        if (dialog) RedrawWindow(dialog, nullptr, nullptr,
            RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
    }

    // ---------------------------------------------------------------- icons
    void destroyIcons() {
        for (auto& icon : icons) {
            if (icon) DestroyIcon(icon);
            icon = nullptr;
        }
        iconPaths = {};
    }
    void ensureIcon(Game game, const std::wstring& path) {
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

    // ---------------------------------------------------------------- feedback
    void feedback(const std::wstring& message, FeedbackKind kind) {
        feedbackMessage = message;
        feedbackKind = kind;
        feedbackUntil = GetTickCount64() + (kind == FeedbackKind::Error ? 8000 : 4000);
        if (dialog) {
            SetTimer(dialog, 1, kind == FeedbackKind::Error ? 8000 : 4000, nullptr);
            refreshFooter();
        }
    }
    std::wstring defaultHint() const {
        return label(L"关闭窗口后程序会留在托盘", L"The app stays in the tray after closing.");
    }
    std::wstring dirtyHint() const {
        return label(L"有未保存的更改", L"Unsaved changes");
    }
    void refreshFooter() {
        if (!dialog) return;
        std::wstring value;
        FeedbackKind kind = FeedbackKind::Hint;
        if (!feedbackMessage.empty() && GetTickCount64() < feedbackUntil) {
            value = feedbackMessage;
            kind = feedbackKind;
        } else {
            feedbackMessage.clear();
            if (dirty()) {
                value = dirtyHint();
                kind = FeedbackKind::Warning;
            } else {
                value = defaultHint();
                kind = FeedbackKind::Hint;
            }
        }
        shownFeedbackKind = kind;
        set(IDC_FEEDBACK, value);
        EnableWindow(GetDlgItem(dialog, IDC_SAVE), dirty());
        if (auto field = GetDlgItem(dialog, IDC_FEEDBACK))
            InvalidateRect(field, nullptr, TRUE);
    }
    COLORREF feedbackColor() const {
        switch (shownFeedbackKind) {
        case FeedbackKind::Success: return palette.success;
        case FeedbackKind::Warning: return palette.warning;
        case FeedbackKind::Error: return palette.danger;
        case FeedbackKind::Info:
        case FeedbackKind::Hint:
        default: return palette.textSecondary;
        }
    }

    // ---------------------------------------------------------------- data
    void readDrafts() {
        Config cfg;
        try {
            cfg = fs::exists(file) ? Config::load(file, true) : Config::blank();
            lang = cfg.language();
        } catch (...) {
            feedback(label(L"Config.json 无法读取。请修复文件后重新打开程序。",
                           L"Config.json could not be read. Repair it, then reopen the app."),
                FeedbackKind::Error);
        }
        for (auto game : games) {
            auto& draft = drafts[size_t(game)];
            try {
                const auto entry = cfg.get(game);
                draft.path = entry.path.wstring();
                draft.follow = entry.fps == 0;
                if (entry.fps) {
                    draft.follow = false;
                    draft.fps = std::to_wstring(entry.fps);
                }
            } catch (...) {}
        }
    }
    void scan() {
        for (auto game : games) {
            auto& draft = drafts[size_t(game)];
            draft.installed = supportedInstallation(game, draft.path, installations);
            if (draft.installed) continue;
            const auto found = discover(game, installations);
            if (supportedInstallation(game, found, installations)) {
                draft.path = found.wstring();
                draft.installed = true;
                draft.dirty = true;
            }
        }
    }
    void updateStatus(size_t row) {
        if (row >= visible.size()) return;
        const auto& draft = drafts[size_t(gameAt(row))];
        set(control(row, IDC_GAME_STATUS),
            (draft.dirty ? L"\u25CF " : L"\u25CF ") +
                std::wstring(label(draft.dirty ? L"未保存" : L"已配置",
                    draft.dirty ? L"Unsaved" : L"Configured")));
        if (auto status = control(row, IDC_GAME_STATUS))
            InvalidateRect(status, nullptr, TRUE);
    }
    void capture(size_t row) {
        if (row >= visible.size()) return;
        auto& draft = drafts[size_t(gameAt(row))];
        const auto game = gameAt(row);
        auto fps = text(control(row, IDC_GAME_FPS));
        if (!allowsRefreshRate(game)) {
            const auto selection = SendMessageW(control(row, IDC_GAME_FPS_CHOICE), CB_GETCURSEL, 0, 0);
            if (selection == CB_ERR) return;
            fps = std::to_wstring(starRailFps[size_t(selection)]);
        }
        if (fps != draft.fps) {
            draft.fps = fps;
            draft.dirty = true;
            updateStatus(row);
            refreshFooter();
        }
    }
    void captureRows() {
        for (size_t row = 0; row < visible.size(); ++row) capture(row);
    }

    // ---------------------------------------------------------------- text
    void localize() {
        set(IDC_TITLE, label(L"游戏设置", L"Game settings"));
        set(IDC_LANGUAGE_ZH, L"简体中文");
        set(IDC_LANGUAGE_EN, L"English");
        set(IDC_REGION_CN, label(L"国服", L"CN"));
        set(IDC_REGION_GLOBAL, label(L"国际服", L"Global"));
        set(IDC_EMPTY_TITLE, region
            ? label(L"未检测到已安装的国际服游戏", L"No installed global games found")
            : label(L"未检测到已安装的国服游戏", L"No installed mainland China games found"));
        set(IDC_EMPTY_RESCAN, label(L"重新检测", L"Rescan"));
        set(IDC_EMPTY_LOCATE, label(L"选择游戏程序…", L"Locate game…"));
        set(IDC_RESCAN, label(L"重新检测", L"Rescan"));
        set(IDC_LOCATE, label(L"选择游戏…", L"Locate…"));
        set(IDC_SAVE, label(L"保存更改", L"Save changes"));
        for (size_t row = 0; row < rows.size(); ++row) {
            SendMessageW(control(row, IDC_GAME_BROWSE), WM_SETTEXT, 0,
                reinterpret_cast<LPARAM>(label(L"更换路径", L"Change")));
            SendMessageW(control(row, IDC_GAME_LAUNCH), WM_SETTEXT, 0,
                reinterpret_cast<LPARAM>(label(L"启动游戏", L"Launch")));
            SendMessageW(control(row, IDC_GAME_LINK), WM_SETTEXT, 0,
                reinterpret_cast<LPARAM>(label(L"创建桌面快捷方式", L"Desktop shortcut")));
            SendMessageW(control(row, IDC_GAME_TOGGLE_LABEL), WM_SETTEXT, 0,
                reinterpret_cast<LPARAM>(label(L"跟随刷新率", L"Follow refresh rate")));
        }
    }

    // ---------------------------------------------------------------- render
    void render() {
        if (!dialog) return;
        rendering = true;
        visible.clear();
        for (auto game : games)
            if (info(game).global == bool(region) && drafts[size_t(game)].installed)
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
            auto& draft = drafts[size_t(game)];
            show(rows[row] + IDC_GAME_NAME, true);
            show(rows[row] + IDC_GAME_PATH, true);
            show(rows[row] + IDC_GAME_BROWSE, true);
            show(rows[row] + IDC_GAME_LAUNCH, true);
            show(rows[row] + IDC_GAME_LINK, true);
            show(rows[row] + IDC_GAME_STATUS, true);
            set(control(row, IDC_GAME_NAME), title(game, lang));
            set(control(row, IDC_GAME_PATH), draft.path);
            set(control(row, IDC_GAME_FPS), draft.fps);
            if (!allowsRefreshRate(game)) {
                auto selected = std::ranges::find_if(starRailFps,[&](int fps){
                    return std::to_wstring(fps)==draft.fps;
                });
                auto index = selected==starRailFps.end() ? starRailFps.size()-1 : size_t(selected-starRailFps.begin());
                SendMessageW(control(row, IDC_GAME_FPS_CHOICE), CB_SETCURSEL, index, 0);
            }
            const auto target=std::clamp(hz,minimumFps,maximumFps);
            set(control(row, IDC_GAME_HINT), std::to_wstring(target) + L" FPS");
            SendMessageW(control(row, IDC_GAME_AUTO), BM_SETCHECK,
                draft.follow ? BST_CHECKED : BST_UNCHECKED, 0);
            updateStatus(row);
            ensureIcon(game, draft.path);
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

    // ---------------------------------------------------------------- layout
    void resizeWindow(int width, int height) {
        if (currentWidth == width && currentHeight == height) return;
        RECT outer{0, 0, width, height};
        AdjustWindowRectExForDpi(&outer, DWORD(GetWindowLongW(dialog, GWL_STYLE)), FALSE,
            DWORD(GetWindowLongW(dialog, GWL_EXSTYLE)), dpi);
        RECT current{};
        GetWindowRect(dialog, &current);
        int x = current.left;
        int y = current.top;
        const int outerWidth = outer.right - outer.left;
        const int outerHeight = outer.bottom - outer.top;
        MONITORINFO monitor{sizeof(monitor)};
        if (GetMonitorInfoW(MonitorFromWindow(dialog, MONITOR_DEFAULTTONEAREST), &monitor)) {
            if (y + outerHeight > monitor.rcWork.bottom)
                y = monitor.rcWork.bottom - outerHeight;
            if (y < monitor.rcWork.top) y = monitor.rcWork.top;
            x=std::clamp(x, int(monitor.rcWork.left),
                std::max(int(monitor.rcWork.left),int(monitor.rcWork.right)-outerWidth));
        }
        SetWindowPos(dialog, nullptr, x, y, outerWidth, outerHeight,
            SWP_NOZORDER | SWP_NOACTIVATE);
        currentWidth = width;
        currentHeight = height;
    }
    void centerWindow() {
        if (centered || !dialog) return;
        RECT window{};
        GetWindowRect(dialog, &window);
        MONITORINFO monitor{sizeof(monitor)};
        if (!GetMonitorInfoW(MonitorFromWindow(owner ? owner : dialog, MONITOR_DEFAULTTONEAREST),
                &monitor))
            return;
        const int width = window.right - window.left;
        const int height = window.bottom - window.top;
        const int x = monitor.rcWork.left + (monitor.rcWork.right - monitor.rcWork.left - width) / 2;
        const int y = monitor.rcWork.top + (monitor.rcWork.bottom - monitor.rcWork.top - height) / 2;
        SetWindowPos(dialog, nullptr, x, y, 0, 0,
            SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        centered = true;
    }
    void layoutRow(size_t row, const RECT& card, bool compact) {
        const int pad = S(16);
        const int iconSize = S(44);
        iconRects[row] = {card.left + pad, card.top + pad, card.left + pad + iconSize,
            card.top + pad + iconSize};
        const int contentX = card.left + pad + iconSize + S(12);
        const int right = card.right - pad;
        const int launchWidth = S(104);
        const int launchHeight = S(30);
        const int launchX = right - launchWidth;
        const int launchY = card.top + S(11);
        const int statusWidth = compact ? 0 : S(88);
        const int statusX = launchX - S(10) - statusWidth;
        const int nameX = contentX;
        const int nameY = card.top + S(12);
        const int nameWidth = std::max(S(80), statusX - nameX - S(8));
        place(control(row, IDC_GAME_NAME), nameX, nameY, nameWidth, S(20));
        place(control(row, IDC_GAME_STATUS), statusX, nameY, statusWidth, S(20), !compact);
        place(control(row, IDC_GAME_LAUNCH), launchX, launchY, launchWidth, launchHeight);

        const int pathY = card.top + S(45);
        const int browseWidth = S(64);
        place(control(row, IDC_GAME_PATH), contentX, pathY,
            std::max(S(80), right - contentX - browseWidth - S(6)), S(18));
        place(control(row, IDC_GAME_BROWSE), right - browseWidth, card.top + S(42), browseWidth, S(24));

        const auto game=gameAt(row);
        const auto& draft=drafts[size_t(game)];
        const bool flexible=allowsRefreshRate(game);
        const int controlsX=card.left+pad;
        const int bottomY=card.top+S(71);
        const int linkWidth=S(136);
        const int fieldWidth=S(120);
        const int fieldX=right-fieldWidth-(compact ? 0 : linkWidth+S(10));
        const int labelX=controlsX+S(43);
        place(control(row, IDC_GAME_AUTO),controlsX,bottomY+S(2),S(36),S(20),flexible);
        place(control(row, IDC_GAME_TOGGLE_LABEL),labelX,bottomY,
            std::max(1,fieldX-labelX-S(6)),S(23),flexible);
        place(control(row, IDC_GAME_HINT),fieldX,bottomY,S(98),S(22),flexible && draft.follow);
        place(control(row, IDC_GAME_FPS_CHOICE),controlsX,bottomY,S(124),S(120),!flexible);

        fpsFieldVisible[row]=flexible && !draft.follow;
        if (fpsFieldVisible[row]) {
            const int fieldY=card.top+S(69);
            fpsFieldRects[row]={fieldX,fieldY,fieldX+fieldWidth,fieldY+S(30)};
            place(control(row, IDC_GAME_FPS_LABEL),fieldX+S(8),fieldY+S(7),S(26),S(16));
            place(control(row, IDC_GAME_FPS_MINUS),fieldX+S(34),fieldY+S(1),S(22),S(28));
            place(control(row, IDC_GAME_FPS),fieldX+S(56),fieldY+S(3),S(38),S(24));
            place(control(row, IDC_GAME_FPS_PLUS),fieldX+S(94),fieldY+S(1),S(22),S(28));
        } else {
            fpsFieldRects[row]={};
            for (int field : {IDC_GAME_FPS_LABEL,IDC_GAME_FPS_MINUS,IDC_GAME_FPS,IDC_GAME_FPS_PLUS})
                place(control(row,field),0,0,0,0,false);
        }
        place(control(row, IDC_GAME_LINK),right-linkWidth,card.top+S(compact ? 101 : 70),linkWidth,S(26));
    }
    void scrollTo(int offset) {
        const int next=std::clamp(offset,0,scrollLimit);
        if (next==scrollOffset) return;
        scrollOffset=next;
        layout();
        RedrawWindow(dialog,nullptr,nullptr,RDW_INVALIDATE | RDW_ALLCHILDREN);
    }
    void revealFocusedControl() {
        const auto focus=GetFocus();
        if (!focus || !IsChild(dialog,focus)) return;
        RECT field{},client{};
        if (!GetWindowRect(focus,&field) || !GetClientRect(dialog,&client)) return;
        MapWindowPoints(nullptr,dialog,reinterpret_cast<POINT*>(&field),2);
        if (field.top<0) scrollTo(scrollOffset+field.top-S(5));
        else if (field.bottom>client.bottom) scrollTo(scrollOffset+field.bottom-client.bottom+S(5));
    }
    void layout() {
        if (!dialog) return;
        MONITORINFO monitor{sizeof(monitor)};
        RECT chrome{};
        AdjustWindowRectExForDpi(&chrome,DWORD(GetWindowLongW(dialog,GWL_STYLE))|WS_VSCROLL,
            FALSE,DWORD(GetWindowLongW(dialog,GWL_EXSTYLE)),dpi);
        int maxWidth=S(widthDip),maxHeight=S(1000);
        if (GetMonitorInfoW(MonitorFromWindow(dialog,MONITOR_DEFAULTTONEAREST),&monitor)) {
            maxWidth=std::max(1,int(monitor.rcWork.right-monitor.rcWork.left-chrome.right+chrome.left));
            maxHeight=std::max(1,int(monitor.rcWork.bottom-monitor.rcWork.top-chrome.bottom+chrome.top));
        }
        const int width=std::min(S(widthDip),maxWidth);
        const bool compact=width<S(580);
        const int height=compact ? S(135) : S(cardHeightDip);
        const int top=S(16);
        const int regionY=top+S(44);
        const int cardTop=regionY+S(50);
        const int count=int(visible.size());
        const int contentBottom=count ? cardTop+count*height+(count-1)*S(cardGapDip) : cardTop+S(156);
        footerTop=contentBottom+S(12);
        const int contentHeight=footerTop+S(compact ? 83 : 62);
        const int viewportHeight=std::min(contentHeight,maxHeight);
        scrollLimit=contentHeight-viewportHeight;
        scrollOffset=std::clamp(scrollOffset,0,scrollLimit);
        ShowScrollBar(dialog,SB_VERT,scrollLimit!=0);
        SCROLLINFO scrolling{sizeof(scrolling),SIF_RANGE|SIF_PAGE|SIF_POS};
        scrolling.nMax=contentHeight-1;
        scrolling.nPage=static_cast<UINT>(viewportHeight);
        scrolling.nPos=scrollOffset;
        SetScrollInfo(dialog,SB_VERT,&scrolling,TRUE);
        const int mark = S(32);
        const int titleX = S(marginDip) + mark + S(10);
        const int titleY = top - S(2);
        const int titleWidth = measure(text(GetDlgItem(dialog, IDC_TITLE)), fonts.title) + S(4);
        place(IDC_TITLE, titleX, titleY, std::min(titleWidth,width-titleX-S(compact ? 35 : 180)), S(32));
        const int pillWidth = measure(kVersion, fonts.smallStrongFont) + S(14);
        versionPill = {titleX + titleWidth + S(8), top + S(5),
            titleX + titleWidth + S(8) + pillWidth, top + S(25)};

        const int langWidth = S(148);
        const int langX = width - S(marginDip) - langWidth;
        const int langY=compact ? regionY : top;
        if (!compact && versionPill.right>langX-S(8)) versionPill={};
        langBox={langX,langY+S(2),langX+langWidth,langY+S(32)};
        place(IDC_LANGUAGE_ZH,langX+S(2),langY+S(4),S(70),S(26));
        place(IDC_LANGUAGE_EN,langX+S(76),langY+S(4),S(70),S(26));
        regionBox = {S(marginDip), regionY, S(marginDip) + S(160), regionY + S(36)};
        place(IDC_REGION_CN, S(marginDip) + S(2), regionY + S(2), S(76), S(32));
        place(IDC_REGION_GLOBAL, S(marginDip) + S(80), regionY + S(2), S(76), S(32));

        const int cardWidth = width - 2 * S(marginDip);
        if (visible.empty()) {
            for (size_t row = 0; row < rows.size(); ++row) {
                cardRects[row] = {};
                iconRects[row] = {};
                fpsFieldRects[row] = {};
                fpsFieldVisible[row] = false;
                for (int field : {IDC_GAME_NAME, IDC_GAME_PATH, IDC_GAME_BROWSE, IDC_GAME_AUTO,
                         IDC_GAME_FPS, IDC_GAME_FPS_LABEL, IDC_GAME_LAUNCH, IDC_GAME_LINK,
                         IDC_GAME_STATUS, IDC_GAME_FPS_MINUS, IDC_GAME_FPS_PLUS,
                         IDC_GAME_HINT, IDC_GAME_TOGGLE_LABEL, IDC_GAME_FPS_CHOICE})
                    place(control(row, field), 0, 0, 0, 0, false);
            }
            emptyArt = {width / 2 - S(28), cardTop + S(2), width / 2 + S(28), cardTop + S(58)};
            place(IDC_EMPTY_TITLE, S(marginDip), cardTop + S(74), width - 2 * S(marginDip), S(26));
            const int buttonY = cardTop + S(108);
            place(IDC_EMPTY_RESCAN, width / 2 - S(127), buttonY, S(118), S(34));
            place(IDC_EMPTY_LOCATE, width / 2 - S(1), buttonY, S(128), S(34));
        } else {
            place(IDC_EMPTY_TITLE, 0, 0, 0, 0, false);
            place(IDC_EMPTY_RESCAN, 0, 0, 0, 0, false);
            place(IDC_EMPTY_LOCATE, 0, 0, 0, 0, false);
            for (size_t row = 0; row < rows.size(); ++row) {
                if (row < visible.size()) {
                    const int y = cardTop + int(row) * (height + S(cardGapDip));
                    cardRects[row] = {S(marginDip), y, S(marginDip) + cardWidth, y + height};
                    layoutRow(row,cardRects[row],compact);
                } else {
                    cardRects[row] = {};
                    iconRects[row] = {};
                    fpsFieldRects[row] = {};
                    for (int field : {IDC_GAME_NAME, IDC_GAME_PATH, IDC_GAME_BROWSE, IDC_GAME_AUTO,
                             IDC_GAME_FPS, IDC_GAME_FPS_LABEL, IDC_GAME_LAUNCH, IDC_GAME_LINK,
                             IDC_GAME_STATUS, IDC_GAME_FPS_MINUS, IDC_GAME_FPS_PLUS,
                             IDC_GAME_HINT, IDC_GAME_TOGGLE_LABEL, IDC_GAME_FPS_CHOICE})
                        place(control(row, field), 0, 0, 0, 0, false);
                }
            }
        }
        const int buttonY=footerTop+S(compact ? 32 : 10);
        const int right = width - S(marginDip);
        const int saveWidth = S(120);
        const int locateWidth = S(100);
        const int rescanWidth = S(92);
        const int saveX = right - saveWidth;
        const int locateX = saveX - S(8) - locateWidth;
        const int rescanX = locateX - S(8) - rescanWidth;
        const bool empty = visible.empty();
        place(IDC_SAVE, saveX, buttonY, saveWidth, S(36));
        place(IDC_LOCATE, locateX, buttonY, locateWidth, S(36), !empty);
        place(IDC_RESCAN, rescanX, buttonY, rescanWidth, S(36), !empty);
        place(IDC_FEEDBACK,S(marginDip),footerTop+S(compact ? 7 : 20),
            (compact || empty) ? right-S(marginDip)-(empty && !compact ? saveWidth+S(8) : 0)
                : std::max(1,rescanX-S(marginDip)-S(12)),S(20));
        resizeWindow(width,viewportHeight);
    }

    // ---------------------------------------------------------------- painting
    COLORREF surfaceColor(int id) const {
        size_t row{};
        int field{};
        if (isRowId(id, row, field)) {
            if (field == IDC_GAME_FPS_LABEL || field == IDC_GAME_FPS_MINUS ||
                field == IDC_GAME_FPS_PLUS)
                return palette.field;
            return palette.card;
        }
        if (id == IDC_LANGUAGE_ZH || id == IDC_LANGUAGE_EN || id == IDC_REGION_CN ||
            id == IDC_REGION_GLOBAL)
            return palette.surface2;
        return palette.page;
    }
    COLORREF textColor(int id) const {
        if (id == IDC_TITLE || id == IDC_EMPTY_TITLE) return palette.text;
        if (id == IDC_FEEDBACK) return feedbackColor();
        size_t row{};
        int field{};
        if (isRowId(id, row, field)) {
            if (row >= visible.size()) return palette.textSecondary;
            if (field == IDC_GAME_NAME || field == IDC_GAME_TOGGLE_LABEL) return palette.text;
            if (field == IDC_GAME_PATH || field == IDC_GAME_HINT) return palette.textSecondary;
            if (field == IDC_GAME_STATUS) {
                return drafts[size_t(gameAt(row))].dirty ? palette.warning : palette.accent;
            }
            if (field == IDC_GAME_FPS_LABEL) return palette.textTertiary;
        }
        return palette.text;
    }
    void paint(HDC dc) {
        RECT client{};
        GetClientRect(dialog, &client);
        FillRect(dc, &client, pageBrush);
        if (!ui::gdiplusReady() || client.right <= 0 || client.bottom <= 0) return;
        HDC memory = CreateCompatibleDC(dc);
        if (!memory) return;
        BITMAPINFO info{};
        info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        info.bmiHeader.biWidth = client.right;
        info.bmiHeader.biHeight = -client.bottom;
        info.bmiHeader.biPlanes = 1;
        info.bmiHeader.biBitCount = 32;
        info.bmiHeader.biCompression = BI_RGB;
        void* bits = nullptr;
        HBITMAP bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
        if (!bitmap) {
            DeleteDC(memory);
            return;
        }
        auto oldBitmap = SelectObject(memory, bitmap);
        FillRect(memory, &client, pageBrush);
        {
            Gdiplus::Graphics graphics(memory);
            graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
            graphics.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);
            graphics.SetCompositingMode(Gdiplus::CompositingModeSourceOver);
            graphics.TranslateTransform(0.0f,-float(scrollOffset));
            // Header mark.
            RECT markRect{S(marginDip), S(16), S(marginDip) + S(32), S(48)};
            ui::drawAppMark(graphics, markRect);
            // Version pill.
            if (versionPill.right > versionPill.left) {
                ui::fillRound(graphics, versionPill, S(10), palette.surface2);
                ui::strokeRound(graphics, versionPill, S(10), palette.cardBorder, 1.0f);
            }
            // Language and region container backgrounds.
            ui::fillRound(graphics, langBox, S(10), palette.surface2);
            ui::strokeRound(graphics, langBox, S(10), palette.cardBorder, 1.0f);
            ui::fillRound(graphics, regionBox, S(11), palette.surface2);
            ui::strokeRound(graphics, regionBox, S(11), palette.cardBorder, 1.0f);
            // Cards.
            for (size_t row = 0; row < visible.size(); ++row) {
                const RECT& card = cardRects[row];
                RECT shadow{card.left + S(1), card.top + S(2), card.right + S(1), card.bottom + S(3)};
                ui::fillRound(graphics, shadow, S(14), palette.shadow, 20);
                ui::fillRound(graphics, card, S(14), palette.card);
                ui::strokeRound(graphics, card, S(14), palette.cardBorder, 1.0f);
                RECT tile = iconRects[row];
                ui::fillRound(graphics, tile, S(12), palette.accentWeak);
                if (fpsFieldVisible[row]) {
                    const RECT& field = fpsFieldRects[row];
                    const bool focused = GetFocus() == control(row, IDC_GAME_FPS);
                    ui::fillRound(graphics, field, S(8), palette.field);
                    ui::strokeRound(graphics, field, S(8),
                        focused ? palette.accent : palette.fieldBorder, focused ? 1.8f : 1.0f);
                }
            }
            // Empty state illustration.
            if (visible.empty() && emptyArt.right > emptyArt.left) {
                ui::fillRound(graphics, emptyArt, S(18), palette.accentWeak);
                RECT monitor{emptyArt.left + S(11), emptyArt.top + S(10),
                    emptyArt.right - S(11), emptyArt.bottom - S(10)};
                ui::drawMonitor(graphics, monitor, palette.accentStrong, 2.0f);
            }
            // Footer separator.
            Gdiplus::SolidBrush separatorBrush(ui::gp(palette.footerLine));
            graphics.FillRectangle(&separatorBrush, Gdiplus::RectF(0, float(footerTop),
                float(client.right), float(std::max(1, S(1)))));
        }
        SetViewportOrgEx(memory,0,-scrollOffset,nullptr);
        SetBkMode(memory, TRANSPARENT);
        // Version text.
        if (versionPill.right > versionPill.left) {
            auto old = SelectObject(memory, fonts.smallStrongFont ? fonts.smallStrongFont : GetStockObject(DEFAULT_GUI_FONT));
            SetTextColor(memory, palette.textSecondary);
            RECT pill = versionPill;
            DrawTextW(memory, kVersion, -1, &pill, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
            SelectObject(memory, old);
        }
        // Game icons or letter fallbacks.
        for (size_t row = 0; row < visible.size(); ++row) {
            const auto game = gameAt(row);
            const RECT& tile = iconRects[row];
            if (icons[size_t(game)]) {
                DrawIconEx(memory, tile.left, tile.top, icons[size_t(game)],
                    tile.right - tile.left, tile.bottom - tile.top, 0, nullptr, DI_NORMAL);
            } else {
                const std::wstring titleText = title(game, lang);
                std::wstring initial = titleText.substr(0, 1);
                auto old = SelectObject(memory,
                    fonts.cardTitle ? fonts.cardTitle : GetStockObject(DEFAULT_GUI_FONT));
                SetTextColor(memory, palette.accentStrong);
                RECT letter = tile;
                DrawTextW(memory, initial.c_str(), -1, &letter,
                    DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
                SelectObject(memory, old);
            }
        }
        SetViewportOrgEx(memory,0,0,nullptr);
        BitBlt(dc, 0, 0, client.right, client.bottom, memory, 0, 0, SRCCOPY);
        SelectObject(memory, oldBitmap);
        DeleteObject(bitmap);
        DeleteDC(memory);
    }
    void drawButton(const DRAWITEMSTRUCT& item) {
        const int id = int(item.CtlID);
        RECT r = item.rcItem;
        const bool disabled = (item.itemState & ODS_DISABLED) != 0;
        const bool pressed = (item.itemState & ODS_SELECTED) != 0;
        const bool focused = (item.itemState & ODS_FOCUS) != 0;
        const bool hot = GetPropW(item.hwndItem, hotProp) != nullptr;
        size_t row{};
        int field{};
        const bool isRow = isRowId(id, row, field);
        const bool segment = id == IDC_LANGUAGE_ZH || id == IDC_LANGUAGE_EN ||
            id == IDC_REGION_CN || id == IDC_REGION_GLOBAL;
        const bool primary = id == IDC_SAVE || id == IDC_EMPTY_RESCAN ||
            (isRow && field == IDC_GAME_LAUNCH);
        const bool secondary = id == IDC_EMPTY_LOCATE;
        const bool link = isRow && (field == IDC_GAME_BROWSE || field == IDC_GAME_LINK);
        const bool ghost = id == IDC_RESCAN || id == IDC_LOCATE || (isRow && field == IDC_GAME_LINK);
        const bool stepper = isRow && (field == IDC_GAME_FPS_MINUS || field == IDC_GAME_FPS_PLUS);
        const bool toggle = isRow && field == IDC_GAME_AUTO;
        const COLORREF surface = surfaceColor(id);
        const int radius = S(8);
        int textWidth = 0;
        std::wstring caption = text(item.hwndItem);
        HFONT textFont = primary || secondary ? fonts.button : fonts.buttonSmall;
        if (stepper) textFont = fonts.bodyStrong;
        if (toggle) textFont = fonts.body;
        if (!toggle) {
            HDC measureDc = GetDC(item.hwndItem);
            auto old = SelectObject(measureDc, textFont ? textFont : GetStockObject(DEFAULT_GUI_FONT));
            SIZE size{};
            if (!caption.empty())
                GetTextExtentPoint32W(measureDc, caption.c_str(), int(caption.size()), &size);
            SelectObject(measureDc, old);
            ReleaseDC(item.hwndItem, measureDc);
            textWidth = size.cx;
        }
        const bool selected = (id == IDC_LANGUAGE_ZH && lang == Language::Chinese) ||
            (id == IDC_LANGUAGE_EN && lang == Language::English) ||
            (id == IDC_REGION_CN && region == 0) || (id == IDC_REGION_GLOBAL && region == 1);
        const int iconSize = S(14);
        const int iconGap = S(6);
        const bool hasIcon = primary || hasGlyph(id);
        const int contentWidth = textWidth + (hasIcon ? iconSize + iconGap : 0);
        const int startX = r.left + (r.right - r.left - contentWidth) / 2;
        {
            Gdiplus::Graphics graphics(item.hDC);
            graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
            graphics.SetCompositingMode(Gdiplus::CompositingModeSourceOver);
            Gdiplus::SolidBrush surfaceBrushGp(ui::gp(surface));
            graphics.FillRectangle(&surfaceBrushGp, Gdiplus::RectF(float(r.left), float(r.top),
                float(r.right - r.left), float(r.bottom - r.top)));
            COLORREF fill = surface;
            COLORREF border = surface;
            bool useBorder = false;
            COLORREF textColorValue = palette.text;
            if (primary) {
                fill = disabled ? palette.surface2 : (pressed ? palette.primaryPressed :
                    (hot ? palette.primaryHover : palette.primary));
                textColorValue = disabled ? palette.textTertiary : palette.onAccent;
            } else if (secondary) {
                fill = disabled ? palette.surface2 : (hot ? palette.ghostHover : palette.card);
                border = palette.cardBorder;
                useBorder = true;
                textColorValue = disabled ? palette.textTertiary : palette.text;
            } else if (link) {
                fill = disabled ? surface : (hot ? palette.accentWeak : surface);
                textColorValue = disabled ? palette.textTertiary : palette.accentStrong;
            } else if (ghost) {
                fill = disabled ? surface : (hot ? palette.ghostHover : surface);
                textColorValue = disabled ? palette.textTertiary : palette.textSecondary;
            } else if (segment) {
                if (selected) {
                    fill = palette.card;
                    border = palette.cardBorder;
                    useBorder = true;
                    textColorValue = palette.text;
                } else {
                    fill = hot ? palette.ghostHover : surface;
                    textColorValue = palette.textSecondary;
                }
            } else if (stepper) {
                fill = disabled ? surface : (hot ? palette.ghostHover : surface);
                textColorValue = disabled ? palette.textTertiary : palette.textSecondary;
            } else if (toggle) {
                fill = surface;
            }
            ui::fillRound(graphics, r, radius, fill);
            if (useBorder) ui::strokeRound(graphics, r, radius, border, 1.0f);
            if (focused) {
                RECT ring{r.left + S(1), r.top + S(1), r.right - S(1), r.bottom - S(1)};
                ui::strokeRound(graphics, ring, std::max(2, radius - S(1)),
                    primary ? palette.onAccent : palette.accent, 1.6f);
            }
            if (toggle) {
                const bool checked = isRow && row < visible.size() &&
                    drafts[size_t(gameAt(row))].follow;
                const int trackWidth = S(36);
                const int trackHeight = S(20);
                RECT track{r.left + (r.right - r.left - trackWidth) / 2,
                    r.top + (r.bottom - r.top - trackHeight) / 2,
                    r.left + (r.right - r.left - trackWidth) / 2 + trackWidth,
                    r.top + (r.bottom - r.top - trackHeight) / 2 + trackHeight};
                ui::fillRound(graphics, track, trackHeight / 2,
                    disabled ? palette.toggleOff : (checked ? palette.primary : palette.toggleOff));
                const int knob = trackHeight - S(4);
                RECT knobRect{checked ? track.right - S(2) - knob : track.left + S(2),
                    track.top + S(2), 0, track.bottom - S(2)};
                knobRect.right = knobRect.left + knob;
                Gdiplus::SolidBrush knobBrush(ui::gp(disabled ? palette.textTertiary : RGB(255, 255, 255)));
                graphics.FillEllipse(&knobBrush, Gdiplus::RectF(float(knobRect.left),
                    float(knobRect.top), float(knobRect.right - knobRect.left),
                    float(knobRect.bottom - knobRect.top)));
            } else if (stepper) {
                Gdiplus::Pen pen(ui::gp(textColorValue), std::max(1.5f, float(S(1))));
                pen.SetStartCap(Gdiplus::LineCapRound);
                pen.SetEndCap(Gdiplus::LineCapRound);
                const float cx = float((r.left + r.right) / 2);
                const float cy = float((r.top + r.bottom) / 2);
                const float half = float(S(5));
                graphics.DrawLine(&pen, Gdiplus::PointF(cx - half, cy), Gdiplus::PointF(cx + half, cy));
                if (field == IDC_GAME_FPS_PLUS)
                    graphics.DrawLine(&pen, Gdiplus::PointF(cx, cy - half), Gdiplus::PointF(cx, cy + half));
            } else if (hasIcon) {
                RECT icon{startX, r.top + (r.bottom - r.top - iconSize) / 2,
                    startX + iconSize, r.top + (r.bottom - r.top - iconSize) / 2 + iconSize};
                if (id == IDC_GAME_LAUNCH) ui::drawPlay(graphics, icon, textColorValue);
                else if (id == IDC_RESCAN || id == IDC_EMPTY_RESCAN)
                    ui::drawRefresh(graphics, icon, textColorValue);
                else if (id == IDC_LOCATE || id == IDC_EMPTY_LOCATE)
                    ui::drawFolder(graphics, icon, textColorValue);
                else if (isRow && field == IDC_GAME_LINK)
                    ui::drawLink(graphics, icon, textColorValue);
            }
            if (segment && !toggle && id != IDC_LANGUAGE_ZH && id != IDC_LANGUAGE_EN) {
                const int badge = S(16);
                RECT badgeRect{r.right - badge - S(12), r.top + (r.bottom - r.top - badge) / 2,
                    r.right - S(12), r.top + (r.bottom - r.top - badge) / 2 + badge};
                ui::fillRound(graphics, badgeRect, badge / 2,
                    selected ? palette.accentWeak : palette.surface2);
            }
        }
        // Text is drawn with GDI so ClearType stays crisp on the themed surface.
        HDC dc = item.hDC;
        auto oldFont = SelectObject(dc, textFont ? textFont : GetStockObject(DEFAULT_GUI_FONT));
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, disabled ? palette.textTertiary : textColorForButton(id, primary, selected));
        if (!caption.empty()) {
            RECT textRect = r;
            if (segment && id != IDC_LANGUAGE_ZH && id != IDC_LANGUAGE_EN)
                textRect.right -= S(28);
            if (hasIcon) {
                textRect.left = startX + iconSize + iconGap;
                textRect.right = textRect.left + textWidth + S(2);
                DrawTextW(dc, caption.c_str(), -1, &textRect,
                    DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
            } else if (segment && id != IDC_LANGUAGE_ZH && id != IDC_LANGUAGE_EN) {
                DrawTextW(dc, caption.c_str(), -1, &textRect,
                    DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
            } else {
                DrawTextW(dc, caption.c_str(), -1, &textRect,
                    DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
            }
        }
        if (segment && id != IDC_LANGUAGE_ZH && id != IDC_LANGUAGE_EN) {
            const int count = countFor(id == IDC_REGION_GLOBAL);
            const int badge = S(16);
            RECT badgeRect{r.right - badge - S(12), r.top + (r.bottom - r.top - badge) / 2,
                r.right - S(12), r.top + (r.bottom - r.top - badge) / 2 + badge};
            wchar_t number[8]{};
            swprintf_s(number, L"%d", count);
            auto oldBadge = SelectObject(dc, fonts.smallStrongFont ? fonts.smallStrongFont : GetStockObject(DEFAULT_GUI_FONT));
            SetTextColor(dc, selected ? palette.accentStrong : palette.textSecondary);
            DrawTextW(dc, number, -1, &badgeRect,
                DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
            SelectObject(dc, oldBadge);
        }
        SelectObject(dc, oldFont);
    }
    COLORREF textColorForButton(int id, bool primary, bool selected) const {
        if (primary) return palette.onAccent;
        if (id == IDC_LANGUAGE_ZH || id == IDC_LANGUAGE_EN || id == IDC_REGION_CN ||
            id == IDC_REGION_GLOBAL)
            return selected ? palette.text : palette.textSecondary;
        if (isLinkStyle(id)) return palette.accentStrong;
        if (id == IDC_EMPTY_LOCATE) return palette.text;
        return palette.textSecondary;
    }
    bool hasGlyph(int id) const {
        size_t row{};
        int field{};
        if (id == IDC_RESCAN || id == IDC_LOCATE || id == IDC_EMPTY_RESCAN || id == IDC_EMPTY_LOCATE)
            return true;
        return isRowId(id, row, field) && (field == IDC_GAME_LAUNCH || field == IDC_GAME_LINK);
    }

    // ---------------------------------------------------------------- actions
    std::optional<Entry> validate(Game game) {
        const auto& draft = drafts[size_t(game)];
        Entry entry{fs::path(draft.path).lexically_normal().make_preferred(), 0};
        if (!supportedInstallation(game, entry.path, installations)) {
            feedback(regionTitle(game, lang) + label(
                L"的安装路径无法验证。请确认游戏已由对应地区的启动器安装。",
                L": installation could not be verified. Check the launcher for this region."),
                FeedbackKind::Error);
            return std::nullopt;
        }
        if (!draft.follow) {
            for (wchar_t digit : draft.fps) {
                if (digit < L'0' || digit > L'9' || entry.fps > maximumFps) {
                    entry.fps = 0;
                    break;
                }
                entry.fps = entry.fps * 10 + digit - L'0';
            }
            if (!validFps(game, entry.fps)) {
                feedback(regionTitle(game, lang) + (allowsRefreshRate(game)
                    ? label(L"的帧率范围是 60–480 FPS。", L": enter an FPS value from 60 to 480.")
                    : label(L"的帧率选项为 30、60 或 120 FPS。", L": choose 30, 60 or 120 FPS.")),
                    FeedbackKind::Error);
                return std::nullopt;
            }
        }
        return entry;
    }
    Config loadForSave() const {
        return fs::exists(file) ? Config::load(file, true) : Config::blank();
    }
    void store(Config& config) const {
        config.setLanguage(lang);
        config.save(file);
        if (owner) PostMessageW(owner, configChangedMessage, 0, 0);
    }
    void save() {
        captureRows();
        auto cfg = loadForSave();
        bool changed = false;
        for (auto game : games) {
            auto& draft = drafts[size_t(game)];
            if (!draft.dirty || !draft.installed) continue;
            auto entry = validate(game);
            if (!entry) return;
            cfg.set(game, *entry);
            changed = true;
        }
        if (!changed) {
            refreshFooter();
            return;
        }
        store(cfg);
        for (auto& draft : drafts)
            if (draft.installed) draft.dirty = false;
        render();
        feedback(label(L"配置已保存。", L"Settings saved."), FeedbackKind::Success);
    }
    void apply(size_t row, bool createLink) {
        capture(row);
        auto game = gameAt(row);
        auto entry = validate(game);
        if (!entry) return;
        auto cfg = loadForSave();
        cfg.set(game, *entry);
        store(cfg);
        drafts[size_t(game)].dirty = false;
        if (createLink) {
            const auto started = GetTickCount64();
            PWSTR raw{};
            winrt::check_hresult(SHGetKnownFolderPath(FOLDERID_Desktop, 0, nullptr, &raw));
            std::unique_ptr<wchar_t, decltype(&CoTaskMemFree)> desktop(raw, CoTaskMemFree);
            shortcut(desktop.get(), processPath(GetCurrentProcess()), game, entry->path);
            log.write("创建快捷方式及通知资源管理器耗时（毫秒）",
                static_cast<unsigned long>(GetTickCount64() - started));
            render();
            feedback(label(L"桌面快捷方式已创建。", L"Desktop shortcut created."),
                FeedbackKind::Success);
        } else {
            if (owner) PostMessageW(owner, WM_COMMAND,
                firstLaunchCommand + static_cast<UINT>(game), 0);
            render();
            feedback(label(L"配置已保存，已发送启动请求。", L"Settings saved. Launch requested."),
                FeedbackKind::Success);
        }
    }
    void stepFps(size_t row, int delta) {
        if (row >= visible.size()) return;
        const auto game = gameAt(row);
        auto& draft = drafts[size_t(game)];
        int value = 0;
        for (wchar_t digit : draft.fps)
            if (digit >= L'0' && digit <= L'9') value = std::min(maximumFps, value * 10 + digit - L'0');
        if (!value) value = minimumFps;
        value = std::clamp(value + delta, minimumFps, maximumFps);
        set(control(row, IDC_GAME_FPS), std::to_wstring(value));
        capture(row);
        if (auto field = control(row, IDC_GAME_FPS)) {
            SendMessageW(field, EM_SETSEL, 0, -1);
            InvalidateRect(field, nullptr, TRUE);
        }
    }
    void browse(std::optional<Game> game) {
        Microsoft::WRL::ComPtr<IFileOpenDialog> picker;
        winrt::check_hresult(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER,
            IID_PPV_ARGS(&picker)));
        const auto pattern = game ? info(*game).exe : L"*.exe";
        const COMDLG_FILTERSPEC filter{game ? info(*game).exe : label(L"游戏程序", L"Game executables"),
            pattern};
        winrt::check_hresult(picker->SetFileTypes(1, &filter));
        winrt::check_hresult(picker->SetOptions(FOS_FORCEFILESYSTEM | FOS_FILEMUSTEXIST | FOS_PATHMUSTEXIST));
        winrt::check_hresult(picker->SetTitle(label(L"选择游戏程序", L"Select the game executable")));
        if (game) {
            const auto folder = fs::path(drafts[size_t(*game)].path).parent_path();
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
                if (info(candidate).global == bool(region) &&
                    supportedInstallation(candidate, path, installations)) {
                    game = candidate;
                    break;
                }
            }
        }
        if (!game || !supportedInstallation(*game, path, installations)) {
            feedback(label(L"无法确认这是此地区支持的游戏程序。",
                           L"This executable could not be verified for the selected region."),
                FeedbackKind::Error);
            return;
        }
        captureRows();
        auto& draft = drafts[size_t(*game)];
        draft.dirty = draft.dirty || draft.path != path.wstring();
        draft.path = path.wstring();
        draft.installed = true;
        render();
        feedback(label(L"已更新游戏路径。", L"Game path updated."), FeedbackKind::Success);
    }
    void setRegion(unsigned next) {
        if (next == region) return;
        captureRows();
        region = next;
        scrollOffset = 0;
        render();
    }
    void setLanguage(Language next) {
        if (next == lang) return;
        lang = next;
        captureRows();
        fonts.create(dpi, lang == Language::Chinese);
        applyFonts();
        try {
            auto cfg = loadForSave();
            store(cfg);
        } catch (...) {
            feedback(label(L"语言已切换，但 Config.json 保存失败。",
                           L"Language changed, but Config.json could not be saved."),
                FeedbackKind::Error);
        }
        render();
    }

    // ---------------------------------------------------------------- window
    bool initialize() {
        dpi = GetDpiForWindow(dialog);
        if (!dpi) dpi = 96;
        SetDialogDpiChangeBehavior(dialog,DDC_DISABLE_ALL,DDC_DISABLE_ALL);
        const auto icon = LoadIconW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(103));
        SendMessageW(dialog, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(icon));
        SendMessageW(dialog, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(icon));
        refreshTheme(true);
        for (int id : {IDC_LANGUAGE_ZH, IDC_LANGUAGE_EN, IDC_REGION_CN, IDC_REGION_GLOBAL,
                 IDC_EMPTY_RESCAN, IDC_EMPTY_LOCATE, IDC_RESCAN, IDC_LOCATE, IDC_SAVE}) {
            SetWindowSubclass(GetDlgItem(dialog, id), buttonProc, UINT_PTR(id),
                reinterpret_cast<DWORD_PTR>(this));
        }
        for (size_t row = 0; row < rows.size(); ++row) {
            for (int field : {IDC_GAME_BROWSE, IDC_GAME_AUTO, IDC_GAME_LAUNCH, IDC_GAME_LINK,
                     IDC_GAME_FPS_MINUS, IDC_GAME_FPS_PLUS}) {
                const int id = rows[row] + field;
                SetWindowSubclass(GetDlgItem(dialog, id), buttonProc, UINT_PTR(id),
                    reinterpret_cast<DWORD_PTR>(this));
            }
            const auto choices = control(row, IDC_GAME_FPS_CHOICE);
            for (int fps : starRailFps) {
                const auto caption = std::to_wstring(fps) + L" FPS";
                SendMessageW(choices, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(caption.c_str()));
            }
            ui::clearWindowTheme(choices);
            SendMessageW(control(row, IDC_GAME_FPS), EM_SETLIMITTEXT, 3, 0);
            if (auto edit = control(row, IDC_GAME_FPS)) {
                // The edit sits inside a painted field; remove the classic
                // single-line border so only the parent's rounded border shows.
                const auto style = GetWindowLongW(edit, GWL_STYLE);
                SetWindowLongW(edit, GWL_STYLE, style & ~LONG(WS_BORDER));
                const auto exStyle = GetWindowLongW(edit, GWL_EXSTYLE);
                SetWindowLongW(edit, GWL_EXSTYLE,
                    exStyle & ~LONG(WS_EX_CLIENTEDGE | WS_EX_STATICEDGE));
                SetWindowPos(edit, nullptr, 0, 0, 0, 0,
                    SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
                ui::clearWindowTheme(edit);
            }
        }
        readDrafts();
        if (lang == Language::English) {
            fonts.create(dpi, false);
            applyFonts();
        }
        scan();
        if (!countFor(false) && countFor(true)) region = 1;
        render();
        centerWindow();
        if (!visible.empty()) SetFocus(control(0, IDC_GAME_LAUNCH));
        else SetFocus(GetDlgItem(dialog, IDC_EMPTY_RESCAN));
        return true;
    }
    void onDpiChanged(UINT nextDpi, const RECT* suggested) {
        if (nextDpi && nextDpi!=dpi) {
            scrollOffset=MulDiv(scrollOffset,int(nextDpi),int(dpi));
            dpi=nextDpi;
        }
        if (suggested)
            SetWindowPos(dialog,nullptr,suggested->left,suggested->top,
                suggested->right-suggested->left,suggested->bottom-suggested->top,
                SWP_NOZORDER|SWP_NOACTIVATE);
        fonts.create(dpi,lang==Language::Chinese);
        createBrushes();
        applyFonts();
        currentWidth=currentHeight=0;
        render();
    }
    void onThemeChanged() {
        refreshTheme(false);
        render();
    }
    void toggleFollow(size_t row) {
        capture(row);
        auto& draft = drafts[size_t(gameAt(row))];
        draft.follow = !draft.follow;
        draft.dirty = true;
        render();
    }
    void handleEditChange(size_t row) {
        if (rendering) return;
        capture(row);
    }
    void hide() {
        ShowWindow(dialog, SW_HIDE);
    }
    INT_PTR dispatch(UINT message, WPARAM wp, LPARAM lp) {
        switch (message) {
        case WM_INITDIALOG:
            return initialize() ? TRUE : FALSE;
        case WM_CLOSE:
            hide();
            return TRUE;
        case WM_COMMAND: {
            const auto id = LOWORD(wp);
            const auto code = HIWORD(wp);
            if (id == IDCANCEL) {
                hide();
                return TRUE;
            }
            if (id == IDOK) {
                save();
                return TRUE;
            }
            if (id == IDC_SAVE && code == BN_CLICKED) {
                save();
                return TRUE;
            }
            if ((id == IDC_RESCAN || id == IDC_EMPTY_RESCAN) && code == BN_CLICKED) {
                captureRows();
                scan();
                render();
                return TRUE;
            }
            if ((id == IDC_LOCATE || id == IDC_EMPTY_LOCATE) && code == BN_CLICKED) {
                browse(std::nullopt);
                return TRUE;
            }
            if (id == IDC_LANGUAGE_ZH && code == BN_CLICKED) {
                setLanguage(Language::Chinese);
                return TRUE;
            }
            if (id == IDC_LANGUAGE_EN && code == BN_CLICKED) {
                setLanguage(Language::English);
                return TRUE;
            }
            if (id == IDC_REGION_CN && code == BN_CLICKED) {
                setRegion(0);
                return TRUE;
            }
            if (id == IDC_REGION_GLOBAL && code == BN_CLICKED) {
                setRegion(1);
                return TRUE;
            }
            size_t row{};
            int field{};
            if (!isRowId(int(id), row, field) || row >= visible.size()) return FALSE;
            if (field == IDC_GAME_FPS_CHOICE && code == CBN_SELCHANGE) {
                handleEditChange(row);
                return TRUE;
            }
            if (field == IDC_GAME_FPS && code == EN_CHANGE) {
                handleEditChange(row);
                return TRUE;
            }
            if (field == IDC_GAME_FPS && (code == EN_SETFOCUS || code == EN_KILLFOCUS)) {
                const RECT& fieldRect = fpsFieldRects[row];
                RECT invalid = fieldRect;
                OffsetRect(&invalid,0,-scrollOffset);
                InflateRect(&invalid, 2, 2);
                InvalidateRect(dialog, &invalid, FALSE);
                if (code == EN_SETFOCUS) SendMessageW(control(row, IDC_GAME_FPS), EM_SETSEL, 0, -1);
                return TRUE;
            }
            if (code != BN_CLICKED) return FALSE;
            switch (field) {
            case IDC_GAME_BROWSE: browse(gameAt(row)); return TRUE;
            case IDC_GAME_AUTO: toggleFollow(row); return TRUE;
            case IDC_GAME_LAUNCH: apply(row, false); return TRUE;
            case IDC_GAME_LINK: apply(row, true); return TRUE;
            case IDC_GAME_FPS_MINUS: stepFps(row, -1); return TRUE;
            case IDC_GAME_FPS_PLUS: stepFps(row, 1); return TRUE;
            default: return FALSE;
            }
        }
        case WM_DRAWITEM: {
            auto item = reinterpret_cast<DRAWITEMSTRUCT*>(lp);
            if (item && item->CtlType == ODT_BUTTON) {
                drawButton(*item);
                return TRUE;
            }
            break;
        }
        case WM_CTLCOLORDLG:
            SetBkColor(reinterpret_cast<HDC>(wp), palette.page);
            return reinterpret_cast<INT_PTR>(pageBrush);
        case WM_CTLCOLORSTATIC: {
            auto controlWindow = reinterpret_cast<HWND>(lp);
            const int id = GetDlgCtrlID(controlWindow);
            const auto surface = surfaceColor(id);
            SetBkColor(reinterpret_cast<HDC>(wp), surface);
            SetTextColor(reinterpret_cast<HDC>(wp), textColor(id));
            SetBkMode(reinterpret_cast<HDC>(wp), TRANSPARENT);
            if (id == IDC_FEEDBACK) return reinterpret_cast<INT_PTR>(pageBrush);
            size_t rowIndex{};
            int fieldIndex{};
            if (isRowId(id, rowIndex, fieldIndex)) {
                if (fieldIndex == IDC_GAME_FPS_LABEL) return reinterpret_cast<INT_PTR>(fieldBrush);
                return reinterpret_cast<INT_PTR>(cardBrush);
            }
            return reinterpret_cast<INT_PTR>(pageBrush);
        }
        case WM_CTLCOLOREDIT: {
            SetBkColor(reinterpret_cast<HDC>(wp), palette.field);
            SetTextColor(reinterpret_cast<HDC>(wp), palette.text);
            SetBkMode(reinterpret_cast<HDC>(wp), OPAQUE);
            return reinterpret_cast<INT_PTR>(fieldBrush);
        }
        case WM_ERASEBKGND:
            return TRUE;
        case WM_PAINT: {
            PAINTSTRUCT paintStruct{};
            if (auto dc = BeginPaint(dialog, &paintStruct)) paint(dc);
            EndPaint(dialog, &paintStruct);
            return TRUE;
        }
        case WM_PRINTCLIENT:
            paint(reinterpret_cast<HDC>(wp));
            return TRUE;
        case WM_TIMER:
            if (wp == 1) {
                KillTimer(dialog, 1);
                feedbackMessage.clear();
                refreshFooter();
                return TRUE;
            }
            break;
        case WM_SETTINGCHANGE:
        case WM_THEMECHANGED:
            if (message == WM_THEMECHANGED || wp == SPI_SETNONCLIENTMETRICS ||
                wp == SPI_SETHIGHCONTRAST) {
                onThemeChanged();
                return TRUE;
            }
            break;
        case WM_VSCROLL:
            if (!lp) {
                SCROLLINFO state{sizeof(state),SIF_TRACKPOS};
                GetScrollInfo(dialog,SB_VERT,&state);
                switch (LOWORD(wp)) {
                case SB_TOP: scrollTo(0); break;
                case SB_BOTTOM: scrollTo(scrollLimit); break;
                case SB_LINEUP: scrollTo(scrollOffset-S(28)); break;
                case SB_LINEDOWN: scrollTo(scrollOffset+S(28)); break;
                case SB_PAGEUP: scrollTo(scrollOffset-currentHeight); break;
                case SB_PAGEDOWN: scrollTo(scrollOffset+currentHeight); break;
                case SB_THUMBTRACK: case SB_THUMBPOSITION: scrollTo(state.nTrackPos); break;
                }
                return TRUE;
            }
            break;
        case WM_DPICHANGED:
            onDpiChanged(HIWORD(wp), reinterpret_cast<const RECT*>(lp));
            return TRUE;
        case WM_KEYDOWN:
            if ((GetKeyState(VK_CONTROL) & 0x8000) && (wp == 'S' || wp == 's')) {
                save();
                return TRUE;
            }
            if (wp == VK_F5) {
                captureRows();
                scan();
                render();
                return TRUE;
            }
            break;
        case WM_NCDESTROY:
            KillTimer(dialog, 1);
            dialog = nullptr;
            break;
        }
        return FALSE;
    }
    static LRESULT CALLBACK buttonProc(HWND hwnd, UINT message, WPARAM wp, LPARAM lp,
        UINT_PTR id, DWORD_PTR ref) {
        auto self = reinterpret_cast<SettingsWindow*>(ref);
        switch (message) {
        case WM_MOUSEMOVE:
            if (!GetPropW(hwnd, hotProp)) {
                SetPropW(hwnd, hotProp, reinterpret_cast<HANDLE>(1));
                InvalidateRect(hwnd, nullptr, TRUE);
                TRACKMOUSEEVENT track{sizeof(track), TME_LEAVE, hwnd, 0};
                TrackMouseEvent(&track);
            }
            break;
        case WM_MOUSELEAVE:
            RemovePropW(hwnd, hotProp);
            InvalidateRect(hwnd, nullptr, TRUE);
            break;
        case WM_SETCURSOR:
            if (self && IsWindowEnabled(hwnd) && isLinkStyle(int(id))) {
                SetCursor(LoadCursorW(nullptr, IDC_HAND));
                return TRUE;
            }
            break;
        case WM_ENABLE:
        case WM_SETFOCUS:
        case WM_KILLFOCUS:
            InvalidateRect(hwnd, nullptr, TRUE);
            break;
        case WM_NCDESTROY:
            RemoveWindowSubclass(hwnd, buttonProc, id);
            RemovePropW(hwnd, hotProp);
            break;
        }
        return DefSubclassProc(hwnd, message, wp, lp);
    }
    static INT_PTR CALLBACK proc(HWND window, UINT message, WPARAM wp, LPARAM lp) {
        if (message == WM_INITDIALOG) {
            auto self = reinterpret_cast<SettingsWindow*>(lp);
            self->dialog = window;
            SetWindowLongPtrW(window, DWLP_USER, reinterpret_cast<LONG_PTR>(self));
        }
        auto self = reinterpret_cast<SettingsWindow*>(GetWindowLongPtrW(window, DWLP_USER));
        if (!self) return FALSE;
        try {
            return self->dispatch(message, wp, lp);
        } catch (const winrt::hresult_error& error) {
            self->log.write("设置窗口操作失败", error.code().value);
        } catch (const std::exception& error) {
            self->log.write(error.what());
        } catch (...) {
            self->log.write("设置窗口操作失败");
        }
        self->feedback(self->label(L"操作失败。请检查 Config.json 格式、文件权限和游戏路径。",
            L"Operation failed. Check Config.json, file permissions and the game path."),
            FeedbackKind::Error);
        return TRUE;
    }

public:
    explicit SettingsWindow(RunLog& runLog) : log(runLog) {}
    ~SettingsWindow() {
        if (dialog) DestroyWindow(dialog);
        fonts.destroy();
        destroyBrushes();
        destroyIcons();
    }
    void show(HWND host, const fs::path& config, UINT launchCommand, UINT changeMessage,
        HKEY installs = HKEY_CURRENT_USER) {
        if (!dialog) {
            owner = host;
            file = config;
            installations = installs;
            firstLaunchCommand = launchCommand;
            configChangedMessage = changeMessage;
            ui::gdiplusReady();
            INITCOMMONCONTROLSEX common{sizeof(common), ICC_STANDARD_CLASSES | ICC_WIN95_CLASSES};
            InitCommonControlsEx(&common);
            CreateDialogParamW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDD_SETTINGS),
                nullptr, proc, reinterpret_cast<LPARAM>(this));
            if (!dialog) winrt::throw_last_error();
        } else {
            const auto currentDpi = GetDpiForWindow(dialog);
            if (currentDpi && currentDpi != dpi) {
                dpi = currentDpi;
                fonts.create(dpi, lang == Language::Chinese);
                createBrushes();
                applyFonts();
                currentWidth = currentHeight = 0;
            }
            captureRows();
            scan();
            refreshTheme(false);
            render();
        }
        ShowWindow(dialog, IsIconic(dialog) ? SW_RESTORE : SW_SHOW);
        SetForegroundWindow(dialog);
        if (visible.empty())
            SetFocus(GetDlgItem(dialog, IDC_EMPTY_RESCAN));
        else
            SetFocus(control(0, IDC_GAME_LAUNCH));
        RedrawWindow(dialog, nullptr, nullptr,
            RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
    }
    bool handle(MSG& message) {
        if (!dialog || !IsWindowVisible(dialog)) return false;
        if (message.message == WM_MOUSEWHEEL && scrollLimit &&
            (message.hwnd==dialog || IsChild(dialog,message.hwnd))) {
            const auto focus=GetFocus();
            size_t row{};
            int field{};
            if (!focus || !isRowId(GetDlgCtrlID(focus),row,field) || field!=IDC_GAME_FPS_CHOICE) {
                scrollTo(scrollOffset-MulDiv(GET_WHEEL_DELTA_WPARAM(message.wParam),S(54),WHEEL_DELTA));
                return true;
            }
        }
        if (message.message == WM_KEYDOWN) {
            if ((GetKeyState(VK_CONTROL) & 0x8000) &&
                (message.wParam == 'S' || message.wParam == 's')) {
                PostMessageW(dialog, WM_COMMAND, MAKEWPARAM(IDC_SAVE, BN_CLICKED), 0);
                return true;
            }
            if (message.wParam == VK_RETURN) {
                const auto focus = GetFocus();
                size_t row{};
                int field{};
                if (focus && isRowId(GetDlgCtrlID(focus), row, field) &&
                    field == IDC_GAME_FPS) {
                    PostMessageW(dialog, WM_COMMAND, IDOK, 0);
                    return true;
                }
            }
        }
        const bool handled=IsDialogMessageW(dialog,&message)!=FALSE;
        if (handled && message.message==WM_KEYDOWN && message.wParam==VK_TAB) revealFocusedControl();
        return handled;
    }
    HWND window() const { return dialog; }
};
