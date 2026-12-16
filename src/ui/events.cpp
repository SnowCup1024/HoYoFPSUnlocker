#include "settings.h"

INT_PTR SettingsWindow::dispatch(UINT message, WPARAM wp, LPARAM lp) {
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
            reviewAutoSetup();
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

LRESULT CALLBACK SettingsWindow::pathProc(HWND hwnd,UINT message,WPARAM wp,LPARAM lp,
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

LRESULT CALLBACK SettingsWindow::buttonProc(HWND hwnd, UINT message, WPARAM wp, LPARAM lp,
    UINT_PTR id, DWORD_PTR ref) {
    auto self = reinterpret_cast<SettingsWindow*>(ref);
    switch (message) {
    case WM_MOUSEMOVE:
        if (!GetPropW(hwnd, hotProp)) {
            TRACKMOUSEEVENT track{sizeof(track), TME_LEAVE, hwnd, 0};
            if (TrackMouseEvent(&track) && SetPropW(hwnd, hotProp, reinterpret_cast<HANDLE>(1)))
                InvalidateRect(hwnd, nullptr, FALSE);
        }
        break;
    case WM_SHOWWINDOW:
        if (wp) break;
        [[fallthrough]];
    case WM_MOUSELEAVE:
        RemovePropW(hwnd, hotProp);
        InvalidateRect(hwnd, nullptr, FALSE);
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
        InvalidateRect(hwnd, nullptr, FALSE);
        break;
    case WM_NCDESTROY:
        RemoveWindowSubclass(hwnd, buttonProc, id);
        RemovePropW(hwnd, hotProp);
        break;
    }
    return DefSubclassProc(hwnd, message, wp, lp);
}
