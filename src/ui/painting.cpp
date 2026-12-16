#include "settings.h"

COLORREF SettingsWindow::surfaceColor(int id) const {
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

COLORREF SettingsWindow::textColor(int id) const {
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

void SettingsWindow::paint(HDC dc) {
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

void SettingsWindow::drawButton(const DRAWITEMSTRUCT& item) {
    const int id = int(item.CtlID);
    RECT r = item.rcItem;
    const bool disabled = (item.itemState & ODS_DISABLED) != 0;
    const bool pressed = (item.itemState & ODS_SELECTED) != 0;
    const bool focused = (item.itemState & ODS_FOCUS) && !disabled &&
        (keyboardNavigation || palette.highContrast);
    const bool hot = !disabled && GetPropW(item.hwndItem, hotProp) != nullptr;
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
    if (!caption.empty()) {
        HDC measureDc = item.hDC;
        auto old = SelectObject(measureDc, textFont ? textFont : GetStockObject(DEFAULT_GUI_FONT));
        SIZE size{};
        GetTextExtentPoint32W(measureDc, caption.c_str(), int(caption.size()), &size);
        SelectObject(measureDc, old);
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
        // Focus belongs to keyboard navigation. Keep the selection underline independent.
        if (focused) {
            const auto color = primary ? palette.onAccent : palette.accentStrong;
            if (palette.highContrast || toggle) {
                RECT ring = r;
                InflateRect(&ring,-1,-1);
                ui::strokeRound(graphics,ring,toggle ? S(10) : radius,color,2.0f);
            } else {
                const int width = std::min(S(24),int(r.right-r.left)-S(6));
                Gdiplus::SolidBrush mark(ui::gp(color));
                graphics.FillRectangle(&mark,int(r.left+r.right-width)/2,S(2),width,S(2));
            }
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

COLORREF SettingsWindow::textColorForButton(int id, bool primary, bool selected) const {
    if (primary) return palette.onAccent;
    if (id == IDC_LANGUAGE_ZH || id == IDC_LANGUAGE_EN || id == IDC_REGION_CN ||
        id == IDC_REGION_GLOBAL)
        return selected ? palette.accentStrong : palette.textSecondary;
    if (id == IDC_CONFIGURE || isLinkStyle(id)) return palette.accentStrong;
    if (id == IDC_EMPTY_LOCATE || id == IDC_BACK) return palette.text;
    return palette.textSecondary;
}

void SettingsWindow::paintPath(HWND field,HDC dc) const {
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
