#pragma once
#include "config.h"
#include "display.h"
#include "log.h"
#include "registry_fps.h"
#include "session.h"
#include "settings_ids.h"
#include "theme.h"
#include <commctrl.h>
#include <shellapi.h>
#include <commoncontrols.h>
#include <propkey.h>
#include <cwchar>
#include <optional>
#include <vector>

inline constexpr wchar_t unlockerAppId[]=L"SnowCup1024.HoYoFPSUnlocker";

class SettingsWindow {
    struct GameSettings {
        std::wstring path;
        int fps = fallbackFps;
        bool follow = true;
        bool installed = false;
    };
    enum class FeedbackKind { Hint, Info, Success, Warning, Error };
    static constexpr std::array rows{IDC_ROW_1, IDC_ROW_2, IDC_ROW_3, IDC_ROW_4};
    static constexpr int widthDip = 640;
    static constexpr int gameIconDip = 40;
    static constexpr int gameIconGapDip = 12;
    static constexpr int launchWidthDip = 96;
    static constexpr int titleGapDip = 10;
    static constexpr int marginDip = 24;
    static constexpr wchar_t hotProp[] = L"HoYoFPSUnlocker.Hot";
    HWND owner{};
    HWND dialog{};
    UINT dpi = 96;
    fs::path file;
    HKEY installations = HKEY_CURRENT_USER;
    RunLog& log;
    int (*configureAll)();
    bool preview = false;
    struct RegistryChange {
        size_t row;
        RegistryFps current;
        int target;
    };
    struct Review {
        std::optional<RegistryChange> change;
        int previousScroll;
    };
    std::optional<Review> review;
    UINT firstLaunchCommand{};
    UINT configChangedMessage{};
    Language lang = Language::Chinese;
    unsigned region = 0;
    std::array<GameSettings, games.size()> profiles;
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
    int headerBottom = 0;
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
    int countFor(bool global) const {
        return int(std::ranges::count_if(games, [&](Game game) {
            return info(game).global == global && profiles[size_t(game)].installed;
        }));
    }
    static bool isRowId(int id, size_t& row, int& field) {
        for (size_t r = 0; r < rows.size(); ++r) {
            const int offset = id - rows[r];
            if (offset >= 0 && offset <= IDC_GAME_FPS_VALUE) {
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
        return isRowId(id, row, field) && field == IDC_GAME_MORE;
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
    void refreshFooter() {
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
    void readProfiles() {
        if (preview) return;
        try {
            const auto config = fs::exists(file) ? Config::load(file, true) : Config::blank();
            lang = config.language();
            for (auto game : games) {
                if (isRegistryGame(game)) continue;
                auto& profile = profiles[size_t(game)];
                try {
                    const auto entry = config.get(game);
                    profile.path = entry.path.wstring();
                    profile.follow = entry.fps == 0;
                    if (entry.fps) profile.fps = entry.fps;
                } catch (...) {
                    // Keep the remaining profiles available when one value is invalid.
                }
            }
        } catch (...) {
            feedback(label(L"无法读取 Config.json，请检查文件格式。",
                           L"Could not read Config.json. Check the file format."), FeedbackKind::Error);
        }
    }
    static Entry configEntry(const GameSettings& profile) {
        return {fs::path(profile.path), profile.follow ? 0 : profile.fps};
    }
    template<class Edit>
    bool persist(Edit&& edit) {
        if (preview) return true;
        try {
            Config::update(file, edit);
            if (owner) PostMessageW(owner, configChangedMessage, 0, 0);
            return true;
        } catch (const winrt::hresult_error& error) {
            log.write("配置更新失败", error.code().value);
        } catch (const std::exception& error) {
            log.write(error.what());
        }
        feedback(label(L"无法更新 Config.json，请检查文件格式和写入权限。",
                       L"Could not update Config.json. Check its format and write permissions."),
            FeedbackKind::Error);
        return false;
    }
    bool updateProfile(Game game,GameSettings next) {
        if (!persist([&](Config& config){
                config.set(game,configEntry(next));
                return true;
            })) return false;
        profiles[size_t(game)] = std::move(next);
        return true;
    }
    void scan() {
        if (preview) return;
        std::array<std::optional<fs::path>, games.size()> detected;
        bool changed = false;
        for (auto game : games) {
            auto& profile = profiles[size_t(game)];
            if (isRegistryGame(game)) {
                const auto path=discover(game,installations);
                profile.path=path.wstring();
                profile.installed=supportedInstallation(game,path,installations);
                continue;
            }
            profile.installed = supportedInstallation(game, profile.path, installations);
            if (profile.installed) continue;
            auto found = discover(game, installations);
            if (!supportedInstallation(game,found,installations)) continue;
            detected[size_t(game)] = std::move(found);
            changed = true;
        }
        if (!changed || !persist([&](Config& config){
                for (auto game : games) {
                    const auto& path = detected[size_t(game)];
                    if (!path) continue;
                    auto entry = config.get(game);
                    if (supportedInstallation(game,entry.path,installations)) continue;
                    entry.path = *path;
                    config.set(game,entry);
                }
                return true;
            })) return;
        readProfiles();
        for (auto game : games) {
            if (isRegistryGame(game)) continue;
            auto& profile = profiles[size_t(game)];
            profile.installed = supportedInstallation(game,profile.path,installations);
        }
    }

    // ---------------------------------------------------------------- text
    void localize() {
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

    // ---------------------------------------------------------------- render
    void render() {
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
            set(control(row, IDC_GAME_NAME), clientTitle(game));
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
    int fpsFieldWidth() const { return S(62)+S(76)+S(26); }
    void layoutFpsField(size_t row, int x, int y, bool editable) {
        const int valueWidth=S(76);
        const int plusX=x+S(62)+valueWidth;
        fpsFieldRects[row]={x,y,x+fpsFieldWidth(),y+S(30)};
        fpsFieldVisible[row]=true;
        place(control(row, IDC_GAME_FPS_LABEL),x+S(8),y+S(5),S(32),S(20));
        place(control(row, IDC_GAME_FPS_MINUS),x+S(40),y+S(1),S(22),S(28));
        place(control(row, IDC_GAME_FPS),x+S(62),y+S(3),valueWidth,S(24),editable);
        place(control(row, IDC_GAME_FPS_VALUE),x+S(62),y+S(3),valueWidth,S(24),!editable);
        place(control(row, IDC_GAME_FPS_PLUS),plusX,y+S(1),S(22),S(28));
    }
    int registryControlsWidth() const {
        return fpsFieldWidth()+S(12)+S(launchWidthDip);
    }
    void layoutRow(size_t row, const RECT& card, bool narrow, bool paired) {
        const auto game=gameAt(row);
        const auto& profile=profiles[size_t(game)];
        const bool registry=isRegistryGame(game);
        const bool follow=!registry && profile.follow;
        const int left = card.left, right = card.right, top = card.top;
        if (registry && (paired || right-left >= registryControlsWidth()+S(282))) {
            const int iconSize = S(gameIconDip);
            const int nameX = left+iconSize+S(gameIconGapDip);
            const int controlsY = top+S(paired ? 74 : 21);
            const int launchX = right-S(launchWidthDip);
            const int fpsX = paired ? left : right-registryControlsWidth();
            const int textEnd = paired ? right : fpsX-S(12);
            iconRects[row]={left,top+S(14),left+iconSize,top+S(14)+iconSize};
            place(control(row,IDC_GAME_NAME),nameX,top+S(13),textEnd-nameX,S(22));
            place(control(row,IDC_GAME_PATH),nameX,top+S(39),textEnd-nameX,S(21));
            layoutFpsField(row,fpsX,controlsY,false);
            place(control(row,IDC_GAME_LAUNCH),launchX,controlsY,S(launchWidthDip),S(30));
            for (int field : {IDC_GAME_AUTO,IDC_GAME_TOGGLE_LABEL,IDC_GAME_HINT,IDC_GAME_MORE})
                show(rows[row]+field,false);
            return;
        }
        const int iconSize = S(gameIconDip);
        iconRects[row] = {left, top+S(16), left+iconSize, top+S(16)+iconSize};
        const int contentX = left + iconSize + S(gameIconGapDip);
        const int launchX = right - S(launchWidthDip);
        const int actionsX = launchX - (registry ? 0 : S(60));
        place(control(row, IDC_GAME_NAME), contentX, top+S(13),
            std::max(1,actionsX-contentX-S(titleGapDip)), S(21));
        place(control(row, IDC_GAME_PATH), contentX, top+S(39),
            std::max(1,(narrow ? right : actionsX-S(10))-contentX), S(21));
        const int actionY = top+S(narrow ? 6 : 20);
        place(control(row, IDC_GAME_MORE), actionsX, actionY, S(54), S(30), !registry);
        place(control(row, IDC_GAME_LAUNCH), launchX, actionY, S(launchWidthDip), S(30));

        const int bottomY = top + S(68);
        const int fieldX = right - fpsFieldWidth();
        const int controlsX = narrow ? left : contentX;
        const int labelX = controlsX + S(43);
        place(control(row, IDC_GAME_AUTO), controlsX, bottomY, S(36), S(20), !registry);
        place(control(row, IDC_GAME_TOGGLE_LABEL), labelX, bottomY,
            std::max(1,fieldX-labelX-S(6)), S(23), !registry);
        place(control(row, IDC_GAME_HINT), right-S(98), bottomY, S(98), S(22), follow);

        if (!follow) {
            layoutFpsField(row,fieldX,bottomY-S(5),!registry);
        } else {
            fpsFieldVisible[row]=false;
            fpsFieldRects[row]={};
            for (int field : {IDC_GAME_FPS_LABEL,IDC_GAME_FPS_MINUS,IDC_GAME_FPS,IDC_GAME_FPS_VALUE,IDC_GAME_FPS_PLUS})
                place(control(row,field),0,0,0,0,false);
        }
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
        const bool narrow=width<S(440);
        const int left=S(marginDip), right=width-left;
        headerBottom=S(narrow ? 88 : 54);
        const int cardTop=headerBottom;
        int contentBottom=cardTop;
        const int middle=width/2, inset=S(16);
        for (size_t row=0; row<visible.size(); ++row) {
            const bool registry=isRegistryGame(gameAt(row));
            if (registry && row+1<visible.size() && isRegistryGame(gameAt(row+1)) &&
                middle-left-inset>=registryControlsWidth()) {
                const int bottom=contentBottom+S(120);
                cardRects[row]={left,contentBottom,middle-inset,bottom};
                cardRects[++row]={middle+inset,contentBottom,right,bottom};
                contentBottom=bottom;
                continue;
            }
            const bool inlineControls=registry && right-left>=registryControlsWidth()+S(282);
            cardRects[row]={left,contentBottom,right,contentBottom+S(inlineControls ? 72 : 108)};
            contentBottom=cardRects[row].bottom;
        }
        if (visible.empty()) contentBottom+=S(172);
        footerTop=contentBottom;
        if (review) {
            headerBottom=S(56);
            RECT bounds{0,0,right-left,0};
            const auto body=text(GetDlgItem(dialog,IDC_REVIEW_BODY));
            HDC dc=GetDC(dialog);
            const auto old=SelectObject(dc,fonts.body);
            DrawTextW(dc,body.c_str(),-1,&bounds,DT_CALCRECT|DT_WORDBREAK|DT_NOPREFIX|DT_EDITCONTROL);
            SelectObject(dc,old);
            ReleaseDC(dialog,dc);
            footerTop=headerBottom+S(48)+bounds.bottom;
        }
        const int contentHeight=footerTop+S(compact && !review ? 83 : 62);
        const int viewportHeight=std::min(contentHeight,maxHeight);
        scrollLimit=contentHeight-viewportHeight;
        scrollOffset=std::clamp(scrollOffset,0,scrollLimit);
        ShowScrollBar(dialog,SB_VERT,scrollLimit!=0);
        SCROLLINFO scrolling{sizeof(scrolling),SIF_RANGE|SIF_PAGE|SIF_POS};
        scrolling.nMax=contentHeight-1;
        scrolling.nPage=static_cast<UINT>(viewportHeight);
        scrolling.nPos=scrollOffset;
        SetScrollInfo(dialog,SB_VERT,&scrolling,TRUE);
        if (review) {
            place(IDC_REVIEW_TITLE,left,S(16),right-left,S(30));
            place(IDC_REVIEW_BODY,left,headerBottom+S(16),right-left,footerTop-headerBottom-S(20));
            place(IDC_BACK,right-S(212),footerTop+S(14),S(100),S(34));
            place(IDC_CONFIRM,right-S(100),footerTop+S(14),S(100),S(34));
            resizeWindow(width,viewportHeight);
            return;
        }
        const int langY=S(narrow ? 5 : 10);
        place(IDC_LANGUAGE_ZH,right-S(144),langY,S(72),S(34));
        place(IDC_LANGUAGE_EN,right-S(72),langY,S(72),S(34));
        place(IDC_REGION_CN,left,headerBottom-S(42),S(64),S(42));
        place(IDC_REGION_GLOBAL,left+S(68),headerBottom-S(42),S(76),S(42));

        if (visible.empty()) {
            for (size_t row = 0; row < rows.size(); ++row) {
                cardRects[row] = {};
                iconRects[row] = {};
                fpsFieldRects[row] = {};
                fpsFieldVisible[row] = false;
                for (int field : {IDC_GAME_NAME, IDC_GAME_PATH, IDC_GAME_AUTO,
                         IDC_GAME_FPS, IDC_GAME_FPS_LABEL, IDC_GAME_LAUNCH, IDC_GAME_MORE,
                         IDC_GAME_FPS_VALUE, IDC_GAME_FPS_MINUS, IDC_GAME_FPS_PLUS,
                         IDC_GAME_HINT, IDC_GAME_TOGGLE_LABEL})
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
                    layoutRow(row,cardRects[row],narrow,cardRects[row].right-cardRects[row].left < right-left);
                } else {
                    cardRects[row] = {};
                    iconRects[row] = {};
                    fpsFieldRects[row] = {};
                    fpsFieldVisible[row] = false;
                    for (int field : {IDC_GAME_NAME, IDC_GAME_PATH, IDC_GAME_AUTO,
                             IDC_GAME_FPS, IDC_GAME_FPS_LABEL, IDC_GAME_LAUNCH, IDC_GAME_MORE,
                             IDC_GAME_FPS_VALUE, IDC_GAME_FPS_MINUS, IDC_GAME_FPS_PLUS,
                             IDC_GAME_HINT, IDC_GAME_TOGGLE_LABEL})
                        place(control(row, field), 0, 0, 0, 0, false);
                }
            }
        }
        const int buttonY=footerTop+S(compact ? 32 : 10);
        const int locateWidth = S(110);
        const int rescanWidth = S(100);
        const int locateX = right - locateWidth;
        const int rescanX = locateX - S(8) - rescanWidth;
        const bool empty = visible.empty();
        place(IDC_LOCATE, locateX, buttonY, locateWidth, S(36), !empty);
        place(IDC_RESCAN, rescanX, buttonY, rescanWidth, S(36), !empty);
        place(IDC_CONFIGURE,left,compact ? footerTop+S(1) : buttonY,S(108),S(36),feedbackMessage.empty());
        place(IDC_FEEDBACK,S(marginDip),footerTop+S(compact ? 7 : 20),
            (compact || empty) ? right-S(marginDip)
                : std::max(1,rescanX-S(marginDip)-S(12)),S(20),!feedbackMessage.empty());
        resizeWindow(width,viewportHeight);
    }

    // ---------------------------------------------------------------- painting
    COLORREF surfaceColor(int id) const {
        size_t row{};
        int field{};
        if (isRowId(id, row, field)) {
            if (field == IDC_GAME_FPS || field == IDC_GAME_FPS_VALUE || field == IDC_GAME_FPS_LABEL || field == IDC_GAME_FPS_MINUS ||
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
        if (id == IDC_FEEDBACK) return feedbackColor();
        size_t row{};
        int field{};
        if (isRowId(id, row, field)) {
            if (row >= visible.size()) return palette.textSecondary;
            if (field == IDC_GAME_NAME || field == IDC_GAME_TOGGLE_LABEL) return palette.text;
            if (field == IDC_GAME_PATH || field == IDC_GAME_HINT) return palette.textSecondary;
            if (field == IDC_GAME_FPS_LABEL) return palette.textSecondary;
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
            Gdiplus::SolidBrush rule(ui::gp(palette.footerLine));
            const auto divider = [&](int y) {
                graphics.FillRectangle(&rule,S(marginDip),y,int(client.right)-2*S(marginDip),S(1));
            };
            divider(headerBottom);
            for (size_t row = 0; !review && row < visible.size(); ++row) {
                const RECT& card=cardRects[row];
                if (card.left>S(marginDip)) {
                    graphics.FillRectangle(&rule,int(card.left)-S(16),int(card.top)+S(14),
                        S(1),int(card.bottom-card.top)-2*S(14));
                } else if (row) divider(card.top);
                if (fpsFieldVisible[row]) {
                    const RECT& field = fpsFieldRects[row];
                    const bool focused = GetFocus() == control(row, IDC_GAME_FPS);
                    ui::fillRound(graphics, field, S(2), palette.field);
                    ui::strokeRound(graphics, field, S(2),
                        focused ? palette.accent : palette.fieldBorder, focused ? 1.8f : 1.0f);
                }
            }
            // Empty state illustration.
            if (!review && visible.empty() && emptyArt.right > emptyArt.left) {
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
        // Game icons or letter fallbacks.
        for (size_t row = 0; !review && row < visible.size(); ++row) {
            const auto game = gameAt(row);
            const RECT& tile = iconRects[row];
            if (icons[size_t(game)]) {
                DrawIconEx(memory, tile.left, tile.top, icons[size_t(game)],
                    tile.right - tile.left, tile.bottom - tile.top, 0, nullptr, DI_NORMAL);
            } else {
                const std::wstring titleText = clientTitle(game);
                std::wstring initial = titleText.substr(0, 1);
                auto old = SelectObject(memory,
                    fonts.heading ? fonts.heading : GetStockObject(DEFAULT_GUI_FONT));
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
        const bool focused = (item.itemState & (ODS_FOCUS | ODS_NOFOCUSRECT)) == ODS_FOCUS;
        const bool hot = GetPropW(item.hwndItem, hotProp) != nullptr;
        size_t row{};
        int field{};
        const bool isRow = isRowId(id, row, field);
        const bool segment = id == IDC_LANGUAGE_ZH || id == IDC_LANGUAGE_EN ||
            id == IDC_REGION_CN || id == IDC_REGION_GLOBAL;
        const bool primary = id == IDC_CONFIRM || id == IDC_EMPTY_RESCAN ||
            (isRow && field == IDC_GAME_LAUNCH);
        const bool secondary = id == IDC_BACK || id == IDC_EMPTY_LOCATE;
        const bool link = id == IDC_CONFIGURE || (isRow && field == IDC_GAME_MORE);
        const bool ghost = id == IDC_RESCAN || id == IDC_LOCATE;
        const bool stepper = isRow && (field == IDC_GAME_FPS_MINUS || field == IDC_GAME_FPS_PLUS);
        const bool toggle = isRow && field == IDC_GAME_AUTO;
        const COLORREF surface = surfaceColor(id);
        const int radius = S(3);
        int textWidth = 0;
        std::wstring caption = text(item.hwndItem);
        HFONT textFont = primary || secondary ? fonts.bodyStrong : fonts.body;
        if (stepper) textFont = fonts.bodyStrong;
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
        const bool hasIcon = (primary && id != IDC_CONFIRM) || id == IDC_EMPTY_LOCATE || ghost || id == IDC_CONFIGURE;
        const int contentWidth = textWidth + (hasIcon ? iconSize + iconGap : 0);
        const int startX = r.left + (r.right - r.left - contentWidth) / 2;
        {
            Gdiplus::Graphics graphics(item.hDC);
            graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
            graphics.SetCompositingMode(Gdiplus::CompositingModeSourceOver);
            graphics.Clear(ui::gp(surface));
            graphics.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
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
                fill = hot ? palette.ghostHover : surface;
            } else if (stepper) {
                fill = disabled ? surface : (hot ? palette.ghostHover : surface);
                textColorValue = disabled ? palette.textTertiary : palette.textSecondary;
            } else if (toggle) {
                fill = surface;
            }
            if (fill != surface) ui::fillRound(graphics, r, radius, fill);
            if (useBorder) {
                RECT frame = r;
                InflateRect(&frame,-1,-1);
                ui::strokeRound(graphics, frame, radius, border, 1.0f);
            }
            if (focused) {
                RECT ring{r.left + S(1), r.top + S(1), r.right - S(1), r.bottom - S(1)};
                ui::strokeRound(graphics, ring, std::max(2, radius - S(1)),
                    primary ? palette.onAccent : palette.accent, 1.6f);
            }
            if (toggle) {
                const bool checked = isRow && row < visible.size() &&
                    profiles[size_t(gameAt(row))].follow;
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
                if (isRow && field == IDC_GAME_LAUNCH) ui::drawPlay(graphics, icon, textColorValue);
                else if (id == IDC_CONFIGURE)
                    ui::drawSliders(graphics, icon, textColorValue);
                else if (id == IDC_RESCAN || id == IDC_EMPTY_RESCAN)
                    ui::drawRefresh(graphics, icon, textColorValue);
                else if (id == IDC_LOCATE || id == IDC_EMPTY_LOCATE)
                    ui::drawFolder(graphics, icon, textColorValue);
            }
            if (selected && (id == IDC_REGION_CN || id == IDC_REGION_GLOBAL)) {
                Gdiplus::SolidBrush underline(ui::gp(palette.accentStrong));
                graphics.FillRectangle(&underline, S(6), int(r.bottom)-S(3), int(r.right)-S(12), S(3));
            }
        }
        // Text is drawn with GDI so ClearType stays crisp on the themed surface.
        HDC dc = item.hDC;
        auto oldFont = SelectObject(dc, textFont ? textFont : GetStockObject(DEFAULT_GUI_FONT));
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, disabled ? palette.textTertiary : textColorForButton(id, primary, selected));
        if (!caption.empty()) {
            RECT textRect = r;
            if (hasIcon) {
                textRect.left = startX + iconSize + iconGap;
                textRect.right = textRect.left + textWidth + S(2);
                DrawTextW(dc, caption.c_str(), -1, &textRect,
                    DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
            } else {
                DrawTextW(dc, caption.c_str(), -1, &textRect,
                    DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
            }
        }
        SelectObject(dc, oldFont);
    }
    COLORREF textColorForButton(int id, bool primary, bool selected) const {
        if (primary) return palette.onAccent;
        if (id == IDC_LANGUAGE_ZH || id == IDC_LANGUAGE_EN || id == IDC_REGION_CN ||
            id == IDC_REGION_GLOBAL)
            return selected ? palette.accentStrong : palette.textSecondary;
        if (id == IDC_CONFIGURE || isLinkStyle(id)) return palette.accentStrong;
        if (id == IDC_EMPTY_LOCATE || id == IDC_BACK) return palette.text;
        return palette.textSecondary;
    }
    // ---------------------------------------------------------------- actions
    void openLocation(size_t row) {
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
    void showMore(size_t row) {
        const auto game = gameAt(row);
        if (isRegistryGame(game)) return;
        HMENU menu = CreatePopupMenu();
        if (!menu) return;
        AppendMenuW(menu, MF_STRING, 1, label(L"更换路径…", L"Change path…"));
        AppendMenuW(menu, MF_STRING, 2, label(L"创建桌面快捷方式", L"Create desktop shortcut"));
        RECT anchor{};
        GetWindowRect(control(row, IDC_GAME_MORE), &anchor);
        const auto command = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTALIGN | TPM_RIGHTBUTTON,
            anchor.right, anchor.bottom, 0, dialog, nullptr);
        DestroyMenu(menu);
        if (row >= visible.size() || gameAt(row) != game) return;
        if (command == 1) browse(game);
        if (command == 2) apply(row, true);
    }
    void apply(size_t row, bool createLink) {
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
    void updateFpsControls(size_t row) {
        const auto game = gameAt(row);
        const auto& profile = profiles[size_t(game)];
        const auto field = control(row, IDC_GAME_FPS);
        const auto value = std::to_wstring(profile.fps);
        if (text(field) != value) {
            const bool previous = rendering;
            rendering = true;
            set(field, value);
            rendering = previous;
        }
        EnableWindow(control(row, IDC_GAME_FPS_MINUS),profile.fps>minimumFps);
        EnableWindow(control(row, IDC_GAME_FPS_PLUS),profile.fps<maximumFps);
    }
    void showRegistryControls(size_t row,const RegistryFps& current) {
        const auto game=gameAt(row);
        const bool available=current.result==GraphicsResult::Applied;
        const auto inGame=current.values[0];
        auto value=available ? std::to_wstring(inGame) : L"—";
        if (available && info(game).series==Series::Honkai && inGame!=current.values[1])
            value+=L"/"+std::to_wstring(current.values[1]);
        set(control(row, IDC_GAME_PATH),L"HKCU\\"+current.branch);
        set(control(row, IDC_GAME_FPS_VALUE),value);
        EnableWindow(control(row, IDC_GAME_FPS_MINUS),available && nextRegistryFps(game,inGame,-1).has_value());
        EnableWindow(control(row, IDC_GAME_FPS_PLUS),available && nextRegistryFps(game,inGame,1).has_value());
    }
    RegistryFps currentRegistry(Game game) const {
        if (!preview) return readRegistryFps(game,installations);
        const int fps = profiles[size_t(game)].fps;
        return {graphicsRegistryPaths(game).primary,GraphicsResult::Applied,{fps,fps},{}};
    }
    void readRegistryControls(size_t row) {
        const auto game=gameAt(row);
        try {
            showRegistryControls(row,currentRegistry(game));
        } catch (const std::system_error& error) {
            log.write("无法读取游戏注册表帧率",error.code().value());
            showRegistryControls(row,{graphicsRegistryPaths(game).primary,GraphicsResult::InvalidSettings,{},{}});
        }
    }
    void beginReview(const wchar_t* titleText, const std::wstring& body,
        std::optional<RegistryChange> change = std::nullopt) {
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
    void finishReview(bool confirmed) {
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
        else if (result==3) feedback(label(L"未检测到原神或星布谷地。",L"No Genshin Impact or Petit Planet found."),FeedbackKind::Warning);
        else feedback(label(L"快捷方式创建失败，请查看日志。",L"Shortcut creation failed. Check the log."),FeedbackKind::Error);
    }
    void stepRegistryFps(size_t row,int direction) {
        const auto game=gameAt(row);
        const auto current=currentRegistry(game);
        showRegistryControls(row,current);
        if (current.result!=GraphicsResult::Applied) {
            feedback(label(L"无法读取当前帧率，请在游戏内保存一次画质设置。",L"Current FPS is unavailable. Save the graphics settings in the game."),
                FeedbackKind::Error);
            return;
        }
        const auto target=nextRegistryFps(game,current.values[0],direction);
        if (!target) return;
        const auto [valueName,fields]=registryGraphics(game);
        auto message=regionTitle(game,lang)+L"\n\n"
            +label(L"注册表键：\n",L"Registry key:\n")+L"HKEY_CURRENT_USER\\"+current.branch+L"\n\n"
            +label(L"值名称：\n",L"Value name:\n")+valueName
            +label(L"\n值类型：REG_BINARY（UTF-8 JSON）\n\n将写入的 JSON 字段（当前 → 目标）",
                   L"\nValue type: REG_BINARY (UTF-8 JSON)\n\nJSON fields (current → target)");
        for (size_t i=0;i<fields.size();++i) {
            const auto field=L"\""+std::wstring(fields[i])+L"\":";
            message+=L"\n"+field+std::to_wstring(current.values[i])+L" → "+field+std::to_wstring(*target);
            if (fields.size()>1) message+=i==0 ? label(L"（局内）",L" (in combat)") : label(L"（局外）",L" (outside combat)");
        }
        beginReview(label(L"确认修改注册表",L"Confirm registry change"),message,RegistryChange{row,current,*target});
    }
    void commitRegistry(const RegistryChange& change) {
        const auto& [row,current,target]=change;
        const auto game=gameAt(row);
        if (preview) {
            profiles[size_t(game)].fps=target;
            feedback(label(L"已模拟更新帧率。",L"Simulated FPS change."),FeedbackKind::Success);
            return;
        }
        if (findRunning(game,profiles[size_t(game)].path)) {
            feedback(label(L"请退出游戏后再修改帧率。",L"Close the game before changing its frame rate."),FeedbackKind::Warning);
            return;
        }
        GraphicsResult result;
        try {
            result=setRegistryFps(game,target,installations,&current);
        } catch (const std::system_error& error) {
            log.write("无法写入游戏注册表帧率",error.code().value());
            feedback(label(L"无法写入注册表，请检查权限。",L"Could not write to the registry. Check access permissions."),FeedbackKind::Error);
            return;
        }
        readRegistryControls(row);
        if (result==GraphicsResult::Applied) {
            const auto name=winrt::to_string(key(game))+" 已写入注册表帧率";
            log.write(name.c_str(),static_cast<unsigned long>(target));
            feedback(label(L"已写入注册表。",L"Registry setting updated."),FeedbackKind::Success);
        } else if (result==GraphicsResult::ChangedSettings) {
            feedback(label(L"注册表设置已变化，请重新确认。",L"The registry settings changed. Confirm the new value again."),FeedbackKind::Warning);
        } else {
            feedback(label(L"无法写入帧率，请检查游戏画质设置。",L"Could not write FPS. Check the game's graphics settings."),FeedbackKind::Error);
        }
    }
    void setFps(size_t row, int fps) {
        const auto game = gameAt(row);
        auto next = profiles[size_t(game)];
        if (next.fps == fps || next.follow) return;
        next.fps = fps;
        updateProfile(game, std::move(next));
    }
    void stepFps(size_t row, int delta) {
        const auto game = gameAt(row);
        if (isRegistryGame(game)) {
            stepRegistryFps(row,delta);
            return;
        }
        setFps(row,std::clamp(profiles[size_t(game)].fps+delta,minimumFps,maximumFps));
        updateFpsControls(row);
    }
    void editFps(size_t row, bool finish) {
        if (rendering || isRegistryGame(gameAt(row))) return;
        const auto input = text(control(row, IDC_GAME_FPS));
        wchar_t* end{};
        const auto value = std::wcstol(input.c_str(), &end, 10);
        if (end != input.c_str() && !*end)
            setFps(row, int(std::clamp<long>(value,minimumFps,maximumFps)));
        if (finish) updateFpsControls(row);
    }
    void browse(std::optional<Game> game) {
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
    void setRegion(unsigned next) {
        if (next == region) return;
        region = next;
        scrollOffset = 0;
        render();
    }
    void setLanguage(Language next) {
        if (next == lang || !persist([&](Config& config){
                config.setLanguage(next);
                return true;
            })) return;
        lang = next;
        fonts.create(dpi, lang == Language::Chinese);
        applyFonts();
        render();
    }

    // ---------------------------------------------------------------- window
    void setTaskbarIdentity(bool remove=false) {
        Microsoft::WRL::ComPtr<IPropertyStore> store;
        auto status=SHGetPropertyStoreForWindow(dialog,IID_PPV_ARGS(&store));
        if (FAILED(status)) {
            if (!remove) log.write("无法设置任务栏标识",status);
            return;
        }
        if (remove) {
            const PROPVARIANT empty{};
            for (const auto& property : {PKEY_AppUserModel_ID,PKEY_AppUserModel_RelaunchCommand,
                     PKEY_AppUserModel_RelaunchDisplayNameResource,PKEY_AppUserModel_RelaunchIconResource})
                store->SetValue(property,empty);
            return;
        }
        auto setProperty=[&](const PROPERTYKEY& property,std::wstring value) {
            PROPVARIANT propertyValue{};
            propertyValue.vt=VT_LPWSTR;
            propertyValue.pwszVal=value.data();
            const auto result=store->SetValue(property,propertyValue);
            if (FAILED(result)) log.write("无法设置任务栏属性",result);
        };
        const auto executable=processPath(GetCurrentProcess()).wstring();
        setProperty(PKEY_AppUserModel_RelaunchCommand,L"\""+executable+L"\"");
        setProperty(PKEY_AppUserModel_RelaunchDisplayNameResource,L"@"+executable+L",-"+std::to_wstring(IDS_APP_NAME));
        setProperty(PKEY_AppUserModel_RelaunchIconResource,executable+L",0");
        setProperty(PKEY_AppUserModel_ID,unlockerAppId);
    }
    bool initialize() {
        dpi = GetDpiForWindow(dialog);
        if (!dpi) dpi = 96;
        SetDialogDpiChangeBehavior(dialog,DDC_DISABLE_ALL,DDC_DISABLE_ALL);
        const auto icon = LoadIconW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(103));
        SendMessageW(dialog, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(icon));
        SendMessageW(dialog, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(icon));
        if (preview) set(dialog, text(dialog) + L"  [预览 / Preview]");
        else setTaskbarIdentity();
        refreshTheme(true);
        for (int id : {IDC_LANGUAGE_ZH, IDC_LANGUAGE_EN, IDC_REGION_CN, IDC_REGION_GLOBAL,
                 IDC_EMPTY_RESCAN, IDC_EMPTY_LOCATE, IDC_RESCAN, IDC_LOCATE, IDC_BACK, IDC_CONFIRM, IDC_CONFIGURE}) {
            SetWindowSubclass(GetDlgItem(dialog, id), buttonProc, UINT_PTR(id),
                reinterpret_cast<DWORD_PTR>(this));
        }
        for (size_t row = 0; row < rows.size(); ++row) {
            SetWindowSubclass(control(row,IDC_GAME_PATH),pathProc,0,reinterpret_cast<DWORD_PTR>(this));
            for (int field : {IDC_GAME_AUTO, IDC_GAME_LAUNCH, IDC_GAME_MORE,
                     IDC_GAME_FPS_MINUS, IDC_GAME_FPS_PLUS}) {
                const int id = rows[row] + field;
                SetWindowSubclass(GetDlgItem(dialog, id), buttonProc, UINT_PTR(id),
                    reinterpret_cast<DWORD_PTR>(this));
            }
            SendMessageW(control(row, IDC_GAME_FPS), EM_SETLIMITTEXT, 20, 0);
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
        for (auto game : games) profiles[size_t(game)].follow = defaultFps(game) == 0;
        readProfiles();
        if (lang == Language::English) {
            fonts.create(dpi, false);
            applyFonts();
        }
        scan();
        if (!countFor(false) && countFor(true)) region = 1;
        render();
        centerWindow();
        focusFirstControl();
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
        const auto game = gameAt(row);
        if (isRegistryGame(game)) return;
        auto next = profiles[size_t(game)];
        next.follow = !next.follow;
        if (updateProfile(game,std::move(next))) render();
    }
    void hide() {
        review.reset();
        ShowWindow(dialog, SW_HIDE);
        if (preview) PostQuitMessage(0);
    }
    void focusFirstControl() {
        if (review) { SetFocus(GetDlgItem(dialog,IDC_BACK)); return; }
        SetFocus(visible.empty() ? GetDlgItem(dialog,IDC_EMPTY_RESCAN) : control(0,IDC_GAME_LAUNCH));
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
            if (review) {
                if (id==IDCANCEL || (id==IDC_BACK && code==BN_CLICKED)) finishReview(false);
                else if (id==IDC_CONFIRM && code==BN_CLICKED && HWND(lp)==GetDlgItem(dialog,IDC_CONFIRM))
                    finishReview(true);
                return TRUE;
            }
            if (id==IDC_CONFIGURE && code==BN_CLICKED) {
                std::wstring setupDetails=label(
                    L"检测两个区服的原神和星布谷地，更新安装路径并创建桌面快捷方式。\n已有同名快捷方式时会追加序号。\n\n默认配置（保留已有帧率设置）",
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
                return TRUE;
            }
            if (id == IDCANCEL) {
                hide();
                return TRUE;
            }
            if ((id == IDC_RESCAN || id == IDC_EMPTY_RESCAN) && code == BN_CLICKED) {
                readProfiles();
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
            if (field == IDC_GAME_PATH && code == STN_CLICKED) {
                openLocation(row);
                return TRUE;
            }
            if (field == IDC_GAME_FPS && code == EN_CHANGE) {
                editFps(row,false);
                return TRUE;
            }
            if (field == IDC_GAME_FPS && (code == EN_SETFOCUS || code == EN_KILLFOCUS)) {
                const RECT& fieldRect = fpsFieldRects[row];
                RECT invalid = fieldRect;
                OffsetRect(&invalid,0,-scrollOffset);
                InflateRect(&invalid, 2, 2);
                InvalidateRect(dialog, &invalid, FALSE);
                if (code == EN_SETFOCUS) SendMessageW(control(row, IDC_GAME_FPS), EM_SETSEL, 0, -1);
                else editFps(row,true);
                return TRUE;
            }
            if (code != BN_CLICKED) return FALSE;
            switch (field) {
            case IDC_GAME_AUTO: toggleFollow(row); return TRUE;
            case IDC_GAME_LAUNCH: apply(row, false); return TRUE;
            case IDC_GAME_MORE: showMore(row); return TRUE;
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
                if (fieldIndex == IDC_GAME_FPS || fieldIndex == IDC_GAME_FPS_VALUE || fieldIndex == IDC_GAME_FPS_LABEL)
                    return reinterpret_cast<INT_PTR>(fieldBrush);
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
            if (!review && wp == VK_F5) {
                readProfiles();
                scan();
                render();
                return TRUE;
            }
            break;
        case WM_NCDESTROY:
            if (!preview) setTaskbarIdentity(true);
            KillTimer(dialog, 1);
            dialog = nullptr;
            break;
        }
        return FALSE;
    }
    void paintPath(HWND field,HDC dc) const {
        RECT bounds{};
        GetClientRect(field,&bounds);
        FillRect(dc,&bounds,cardBrush);
        const auto old=SelectObject(dc,fonts.body);
        SetBkMode(dc,TRANSPARENT);
        SetTextColor(dc,palette.textSecondary);
        auto value=text(field);
        // Font fallback can make CJK glyphs wider than the native static control predicts.
        const auto fits=[&](const std::wstring& line) {
            RECT size{};
            DrawTextW(dc,line.c_str(),-1,&size,DT_NOPREFIX|DT_SINGLELINE|DT_CALCRECT);
            return size.right<=bounds.right-S(2);
        };
        const auto slash=value.rfind(L'\\');
        if (slash!=std::wstring::npos && !fits(value)) {
            const auto suffix=L"..."+value.substr(slash);
            size_t low=0, high=slash;
            while (low<high) {
                const auto mid=(low+high+1)/2;
                if (fits(value.substr(0,mid)+suffix)) low=mid;
                else high=mid-1;
            }
            if (low && IS_HIGH_SURROGATE(value[low-1])) --low;
            value=value.substr(0,low)+suffix;
        }
        DrawTextW(dc,value.c_str(),-1,&bounds,DT_NOPREFIX|DT_SINGLELINE|DT_END_ELLIPSIS);
        SelectObject(dc,old);
    }
    static LRESULT CALLBACK pathProc(HWND hwnd,UINT message,WPARAM wp,LPARAM lp,
        UINT_PTR id,DWORD_PTR ref) {
        auto self=reinterpret_cast<SettingsWindow*>(ref);
        if (message==WM_PAINT) {
            PAINTSTRUCT ps{};
            if (auto dc=BeginPaint(hwnd,&ps)) self->paintPath(hwnd,dc);
            EndPaint(hwnd,&ps);
            return 0;
        }
        if (message==WM_PRINTCLIENT) {
            self->paintPath(hwnd,reinterpret_cast<HDC>(wp));
            return 0;
        }
        if (message==WM_SETCURSOR && GetWindowTextLengthW(hwnd)>0) {
            SetCursor(LoadCursorW(nullptr,IDC_HAND));
            return TRUE;
        }
        if (message==WM_NCDESTROY) RemoveWindowSubclass(hwnd,pathProc,id);
        return DefSubclassProc(hwnd,message,wp,lp);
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
    explicit SettingsWindow(RunLog& runLog, int (*configure)() = nullptr)
        : log(runLog), configureAll(configure) {}
    void showPreview() {
        preview = true;
        for (auto& profile : profiles) profile.installed = true;
        show(nullptr, {}, 0, 0, nullptr);
    }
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
        } else if (!review) {
            const auto currentDpi = GetDpiForWindow(dialog);
            if (currentDpi && currentDpi != dpi) {
                dpi = currentDpi;
                fonts.create(dpi, lang == Language::Chinese);
                createBrushes();
                applyFonts();
                currentWidth = currentHeight = 0;
            }
            readProfiles();
            scan();
            refreshTheme(false);
            render();
        }
        ShowWindow(dialog, IsIconic(dialog) ? SW_RESTORE : SW_SHOW);
        SetForegroundWindow(dialog);
        focusFirstControl();
        RedrawWindow(dialog, nullptr, nullptr,
            RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
    }
    bool handle(MSG& message) {
        if (!dialog || !IsWindowVisible(dialog) ||
            (message.hwnd!=dialog && !IsChild(dialog,message.hwnd))) return false;
        if (message.message == WM_MOUSEWHEEL && scrollLimit &&
            (message.hwnd == dialog || IsChild(dialog, message.hwnd))) {
            scrollTo(scrollOffset - MulDiv(GET_WHEEL_DELTA_WPARAM(message.wParam), S(54), WHEEL_DELTA));
            return true;
        }
        if (message.message == WM_KEYDOWN) {
            if (message.wParam == VK_RETURN) {
                const auto focus = GetFocus();
                size_t row{};
                int field{};
                if (focus && isRowId(GetDlgCtrlID(focus),row,field) && row<visible.size() &&
                    field==IDC_GAME_FPS) {
                    editFps(row,true);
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
