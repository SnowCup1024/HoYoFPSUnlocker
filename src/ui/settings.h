#pragma once
#include "../core/log.h"
#include "../fps/registry_fps.h"
#include "settings_ids.h"
#include "theme.h"
#include <commctrl.h>
#include <optional>
#include <vector>

inline constexpr wchar_t unlockerAppId[]=L"HoYoFPSUnlocker";

class SettingsWindow {
    struct GameSettings {
        std::wstring path;
        int fps = fallbackFps;
        bool follow = true;
        bool installed = false;
        bool betterGI = true;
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
    std::array<bool,games.size()> compatibilityActive{};
    void updateGameTitle(size_t row);
    std::vector<Game> visible;
    ui::Palette palette{};
    ui::Fonts fonts{};
    HBRUSH pageBrush{};
    HBRUSH cardBrush{};
    HBRUSH fieldBrush{};
    std::array<HICON, games.size()> icons{};
    std::array<std::wstring, games.size()> iconPaths{};
    FeedbackKind feedbackKind = FeedbackKind::Hint;
    FeedbackKind shownFeedbackKind = FeedbackKind::Hint;
    std::wstring feedbackMessage;
    ULONGLONG feedbackUntil = 0;
    bool keyboardNavigation = false;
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
public:
    explicit SettingsWindow(RunLog& runLog, int (*configure)() = nullptr)
        : log(runLog), configureAll(configure) {}
    SettingsWindow(const SettingsWindow&) = delete;
    SettingsWindow& operator=(const SettingsWindow&) = delete;
    ~SettingsWindow();
    void setCompatibilityActive(Game game, bool active);
    void showPreview();
    void show(HWND host, const fs::path& config, UINT launchCommand, UINT changeMessage,
        HKEY installs = HKEY_CURRENT_USER);
    bool handle(MSG& message);
    HWND window() const { return dialog; }

private:

    // window.cpp
    HWND control(size_t row, int field) const;
    static std::wstring text(HWND field);
    static void set(HWND field, const std::wstring& value);
    void set(int id, const std::wstring& value);
    void show(int id, bool shown) const;
    int countFor(bool global) const;
    static bool isRowId(int id, size_t& row, int& field);
    static bool isLinkStyle(int id);
    void setTaskbarIdentity(bool remove=false);
    bool initialize();
    void onDpiChanged(UINT nextDpi, const RECT* suggested);
    void onThemeChanged();
    void hide();
    void focusFirstControl();
    static INT_PTR CALLBACK proc(HWND window, UINT message, WPARAM wp, LPARAM lp);

    // events.cpp
    INT_PTR dispatch(UINT message, WPARAM wp, LPARAM lp);
    static LRESULT CALLBACK pathProc(HWND hwnd,UINT message,WPARAM wp,LPARAM lp,
        UINT_PTR id,DWORD_PTR ref);
    static LRESULT CALLBACK buttonProc(HWND hwnd, UINT message, WPARAM wp, LPARAM lp,
        UINT_PTR id, DWORD_PTR ref);

    // profiles.cpp
    void readProfiles();
    static Entry configEntry(const GameSettings& profile);
    template<class Edit>
    bool persist(Edit&& edit);
    bool updateProfile(Game game,GameSettings next);
    void scan();
    void setRegion(unsigned next);
    void setLanguage(Language next);

    // appearance.cpp
    void destroyBrushes();
    void createBrushes();
    void applyFonts();
    void refreshTheme(bool recreateFonts);
    void destroyIcons();
    void ensureIcon(Game game, const std::wstring& path);

    // view.cpp
    void feedback(const std::wstring& message, FeedbackKind kind);
    void refreshFooter();
    COLORREF feedbackColor() const;
    void localize();
    void render();

    // layout.cpp
    void place(HWND field, int x, int y, int width, int height, bool show = true) const;
    void place(int id, int x, int y, int width, int height, bool show = true) const;
    void resizeWindow(int width, int height);
    void centerWindow();
    int fpsFieldWidth() const;
    void layoutFpsField(size_t row, int x, int y, bool editable);
    int registryControlsWidth() const;
    void layoutRow(size_t row, const RECT& card, bool narrow, bool paired);
    void scrollTo(int offset);
    void revealFocusedControl();
    void layout();

    // painting.cpp
    COLORREF surfaceColor(int id) const;
    COLORREF textColor(int id) const;
    void paint(HDC dc);
    void drawButton(const DRAWITEMSTRUCT& item);
    COLORREF textColorForButton(int id, bool primary, bool selected) const;
    void paintPath(HWND field,HDC dc) const;

    // actions.cpp
    void openLocation(size_t row);
    void showMore(size_t row);
    void apply(size_t row, bool createLink);
    void browse(std::optional<Game> game);

    // framerate.cpp
    void updateFpsControls(size_t row, bool syncText = true);
    void showRegistryControls(size_t row,const RegistryFps& current);
    RegistryFps currentRegistry(Game game) const;
    void readRegistryControls(size_t row);
    // review.cpp
    void reviewAutoSetup();
    void beginReview(const wchar_t* titleText, const std::wstring& body,
        std::optional<RegistryChange> change = std::nullopt);
    void finishReview(bool confirmed);

    // framerate.cpp
    void stepRegistryFps(size_t row,int direction);
    void commitRegistry(const RegistryChange& change);
    void setFps(size_t row, int fps);
    void stepFps(size_t row, int delta);
    void editFps(size_t row, bool finish);
    void toggleFollow(size_t row);
};
