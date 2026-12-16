#include "settings.h"

void SettingsWindow::place(HWND field, int x, int y, int width, int height, bool show) const {
    if (!field) return;
    SetWindowPos(field, nullptr, x, y - scrollOffset, std::max(0, width), std::max(0, height),
        SWP_NOACTIVATE | SWP_NOZORDER | (show ? SWP_SHOWWINDOW : SWP_HIDEWINDOW));
}

void SettingsWindow::place(int id, int x, int y, int width, int height, bool show) const {
    place(GetDlgItem(dialog, id), x, y, width, height, show);
}

void SettingsWindow::resizeWindow(int width, int height) {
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

void SettingsWindow::centerWindow() {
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

int SettingsWindow::fpsFieldWidth() const { return S(62)+S(56)+S(26); }

void SettingsWindow::layoutFpsField(size_t row, int x, int y, bool editable) {
    const int valueWidth=fpsFieldWidth()-S(62)-S(26);
    const int plusX=x+S(62)+valueWidth;
    fpsFieldRects[row]={x,y,x+fpsFieldWidth(),y+S(30)};
    fpsFieldVisible[row]=true;
    place(control(row, IDC_GAME_FPS_LABEL),x+S(8),y+S(5),S(32),S(20));
    place(control(row, IDC_GAME_FPS_MINUS),x+S(40),y+S(1),S(22),S(28));
    place(control(row, IDC_GAME_FPS),x+S(62),y+S(3),valueWidth,S(24),editable);
    place(control(row, IDC_GAME_FPS_VALUE),x+S(62),y+S(3),valueWidth,S(24),!editable);
    place(control(row, IDC_GAME_FPS_PLUS),plusX,y+S(1),S(22),S(28));
}

int SettingsWindow::registryControlsWidth() const {
    return fpsFieldWidth()+S(12)+S(launchWidthDip);
}

void SettingsWindow::layoutRow(size_t row, const RECT& card, bool narrow, bool paired) {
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

void SettingsWindow::scrollTo(int offset) {
    const int next=std::clamp(offset,0,scrollLimit);
    if (next==scrollOffset) return;
    scrollOffset=next;
    layout();
    RedrawWindow(dialog,nullptr,nullptr,RDW_INVALIDATE | RDW_ALLCHILDREN);
}

void SettingsWindow::revealFocusedControl() {
    const auto focus=GetFocus();
    if (!focus || !IsChild(dialog,focus)) return;
    RECT field{},client{};
    if (!GetWindowRect(focus,&field) || !GetClientRect(dialog,&client)) return;
    MapWindowPoints(nullptr,dialog,reinterpret_cast<POINT*>(&field),2);
    if (field.top<0) scrollTo(scrollOffset+field.top-S(5));
    else if (field.bottom>client.bottom) scrollTo(scrollOffset+field.bottom-client.bottom+S(5));
}

void SettingsWindow::layout() {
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
