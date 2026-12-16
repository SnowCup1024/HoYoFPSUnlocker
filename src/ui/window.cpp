#include "settings.h"
#include <shlobj.h>
#include <shellapi.h>
#include <propkey.h>
#include <shobjidl.h>
#include <wrl/client.h>

#pragma comment(linker,"/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

HWND SettingsWindow::control(size_t row, int field) const {
    return GetDlgItem(dialog, rows[row] + field);
}

std::wstring SettingsWindow::text(HWND field) {
    std::wstring value(size_t(GetWindowTextLengthW(field)) + 1, 0);
    value.resize(GetWindowTextW(field, value.data(), static_cast<int>(value.size())));
    return value;
}

void SettingsWindow::set(HWND field, const std::wstring& value) {
    if (field) SetWindowTextW(field, value.c_str());
}

void SettingsWindow::set(int id, const std::wstring& value) { set(GetDlgItem(dialog, id), value); }

void SettingsWindow::show(int id, bool shown) const {
    ShowWindow(GetDlgItem(dialog, id), shown ? SW_SHOW : SW_HIDE);
}

int SettingsWindow::countFor(bool global) const {
    return int(std::ranges::count_if(games, [&](Game game) {
        return info(game).global == global && profiles[size_t(game)].installed;
    }));
}

bool SettingsWindow::isRowId(int id, size_t& row, int& field) {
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

bool SettingsWindow::isLinkStyle(int id) {
    size_t row{};
    int field{};
    return isRowId(id, row, field) && field == IDC_GAME_MORE;
}

void SettingsWindow::setTaskbarIdentity(bool remove) {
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

bool SettingsWindow::initialize() {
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

void SettingsWindow::onDpiChanged(UINT nextDpi, const RECT* suggested) {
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

void SettingsWindow::onThemeChanged() {
    refreshTheme(false);
    render();
}

void SettingsWindow::hide() {
    review.reset();
    ShowWindow(dialog, SW_HIDE);
    if (preview) PostQuitMessage(0);
}

void SettingsWindow::focusFirstControl() {
    if (review) { SetFocus(GetDlgItem(dialog,IDC_BACK)); return; }
    SetFocus(visible.empty() ? GetDlgItem(dialog,IDC_EMPTY_RESCAN) : control(0,IDC_GAME_LAUNCH));
}

INT_PTR CALLBACK SettingsWindow::proc(HWND window, UINT message, WPARAM wp, LPARAM lp) {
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

void SettingsWindow::showPreview() {
    preview = true;
    for (auto& profile : profiles) profile.installed = true;
    show(nullptr, {}, 0, 0, nullptr);
}

SettingsWindow::~SettingsWindow() {
    if (dialog) DestroyWindow(dialog);
    fonts.destroy();
    destroyBrushes();
    destroyIcons();
}

void SettingsWindow::show(HWND host, const fs::path& config, UINT launchCommand, UINT changeMessage,
    HKEY installs) {
    keyboardNavigation = false;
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

bool SettingsWindow::handle(MSG& message) {
    if (!dialog || !IsWindowVisible(dialog) ||
        (message.hwnd!=dialog && !IsChild(dialog,message.hwnd))) return false;
    const bool previous = keyboardNavigation;
    if (message.message == WM_KEYDOWN && (message.wParam == VK_TAB ||
        (message.wParam >= VK_LEFT && message.wParam <= VK_DOWN)))
        keyboardNavigation = true;
    if (message.message == WM_LBUTTONDOWN || message.message == WM_RBUTTONDOWN ||
        message.message == WM_POINTERDOWN)
        keyboardNavigation = false;
    if (previous != keyboardNavigation) {
        const auto focused = GetFocus();
        if (focused && IsChild(dialog,focused)) InvalidateRect(focused,nullptr,FALSE);
    }
    if (message.message == WM_MOUSEWHEEL && scrollLimit) {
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
