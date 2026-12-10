#pragma once
#include "common.h"
#include <gdiplus.h>
#include <optional>

// Small, dependency-free drawing helpers for the native settings dialog.
// Everything here is header-only; the only extra system library is gdiplus.lib.
namespace ui {

inline int dip(int value, UINT dpi) {
    return MulDiv(value, int(dpi), 96);
}

inline COLORREF blend(COLORREF a, COLORREF b, int percent) {
    const auto mix = [percent](int x, int y) {
        return (x * (100 - percent) + y * percent) / 100;
    };
    return RGB(mix(GetRValue(a), GetRValue(b)), mix(GetGValue(a), GetGValue(b)),
        mix(GetBValue(a), GetBValue(b)));
}

struct Palette {
    bool highContrast{};
    COLORREF page{};
    COLORREF card{};
    COLORREF cardBorder{};
    COLORREF text{};
    COLORREF textSecondary{};
    COLORREF textTertiary{};
    COLORREF accent{};
    COLORREF accentWeak{};
    COLORREF accentStrong{};
    COLORREF onAccent{};
    COLORREF primary{};
    COLORREF primaryHover{};
    COLORREF primaryPressed{};
    COLORREF surface2{};
    COLORREF field{};
    COLORREF fieldBorder{};
    COLORREF ghostHover{};
    COLORREF toggleOff{};
    COLORREF success{};
    COLORREF warning{};
    COLORREF danger{};
    COLORREF footerLine{};
    COLORREF shadow{};
};

inline bool systemHighContrast() {
    HIGHCONTRASTW info{};
    info.cbSize = sizeof(info);
    if (!SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(info), &info, 0)) return false;
    return (info.dwFlags & HCF_HIGHCONTRASTON) != 0;
}

inline Palette makePalette(bool highContrast = false) {
    Palette p{};
    p.highContrast = highContrast;
    if (highContrast) {
        p.page = GetSysColor(COLOR_WINDOW);
        p.card = p.page;
        p.cardBorder = GetSysColor(COLOR_WINDOWTEXT);
        p.text = GetSysColor(COLOR_WINDOWTEXT);
        p.textSecondary = p.text;
        p.textTertiary = p.text;
        p.accent = GetSysColor(COLOR_HIGHLIGHT);
        p.accentWeak = GetSysColor(COLOR_HIGHLIGHT);
        p.accentStrong = GetSysColor(COLOR_HIGHLIGHT);
        p.onAccent = GetSysColor(COLOR_HIGHLIGHTTEXT);
        p.primary = p.accent;
        p.primaryHover = p.accent;
        p.primaryPressed = p.accent;
        p.surface2 = GetSysColor(COLOR_BTNFACE);
        p.field = GetSysColor(COLOR_WINDOW);
        p.fieldBorder = p.cardBorder;
        p.ghostHover = p.surface2;
        p.toggleOff = p.cardBorder;
        p.success = p.text;
        p.warning = p.text;
        p.danger = p.text;
        p.footerLine = p.cardBorder;
        p.shadow = p.cardBorder;
        return p;
    }
    p.page = RGB(243, 243, 245);
    p.card = RGB(255, 255, 255);
    p.cardBorder = RGB(226, 226, 231);
    p.text = RGB(25, 25, 29);
    p.textSecondary = RGB(103, 103, 114);
    p.textTertiary = RGB(151, 151, 162);
    p.accent = RGB(11, 158, 109);
    p.accentWeak = RGB(227, 246, 238);
    p.accentStrong = RGB(4, 120, 87);
    p.onAccent = RGB(255, 255, 255);
    p.primary = RGB(4, 120, 87);
    p.primaryHover = RGB(6, 95, 70);
    p.primaryPressed = RGB(4, 80, 60);
    p.surface2 = RGB(236, 236, 240);
    p.field = RGB(255, 255, 255);
    p.fieldBorder = RGB(214, 214, 222);
    p.ghostHover = RGB(240, 240, 244);
    p.toggleOff = RGB(203, 203, 212);
    p.success = RGB(11, 138, 95);
    p.warning = RGB(180, 83, 9);
    p.danger = RGB(180, 35, 24);
    p.footerLine = RGB(226, 226, 231);
    p.shadow = RGB(16, 24, 40);
    return p;
}

inline bool gdiplusReady() {
    static const bool ready = [] {
        Gdiplus::GdiplusStartupInput input;
        ULONG_PTR token{};
        return Gdiplus::GdiplusStartup(&token, &input, nullptr) == Gdiplus::Ok;
    }();
    return ready;
}

inline Gdiplus::Color gp(COLORREF color, BYTE alpha = 255) {
    return Gdiplus::Color(alpha, GetRValue(color), GetGValue(color), GetBValue(color));
}

inline void roundPath(Gdiplus::GraphicsPath& path, const RECT& r, int radius) {
    const float left = float(r.left), top = float(r.top);
    const float right = float(r.right), bottom = float(r.bottom);
    const int shortest = std::min(int(r.right - r.left), int(r.bottom - r.top));
    const int clamped = std::max(0, std::min(radius, shortest / 2));
    const float d = float(clamped);
    if (d <= 0) {
        path.AddRectangle(Gdiplus::RectF(left, top, right - left, bottom - top));
        return;
    }
    path.AddArc(left, top, d * 2, d * 2, 180, 90);
    path.AddArc(right - d * 2, top, d * 2, d * 2, 270, 90);
    path.AddArc(right - d * 2, bottom - d * 2, d * 2, d * 2, 0, 90);
    path.AddArc(left, bottom - d * 2, d * 2, d * 2, 90, 90);
    path.CloseFigure();
}

inline void fillRound(Gdiplus::Graphics& g, const RECT& r, int radius, COLORREF color,
    BYTE alpha = 255) {
    Gdiplus::GraphicsPath path;
    roundPath(path, r, radius);
    Gdiplus::SolidBrush brush(gp(color, alpha));
    g.FillPath(&brush, &path);
}

inline void strokeRound(Gdiplus::Graphics& g, const RECT& r, int radius, COLORREF color,
    float width = 1.0f, BYTE alpha = 255) {
    Gdiplus::GraphicsPath path;
    roundPath(path, r, radius);
    Gdiplus::Pen pen(gp(color, alpha), width);
    g.DrawPath(&pen, &path);
}

inline void fillCircle(Gdiplus::Graphics& g, int cx, int cy, int radius, COLORREF color,
    BYTE alpha = 255) {
    Gdiplus::SolidBrush brush(gp(color, alpha));
    g.FillEllipse(&brush, Gdiplus::RectF(float(cx - radius), float(cy - radius),
        float(radius * 2), float(radius * 2)));
}

inline void drawPlay(Gdiplus::Graphics& g, const RECT& r, COLORREF color) {
    const float x = float(r.left), y = float(r.top), w = float(r.right - r.left),
        h = float(r.bottom - r.top);
    Gdiplus::PointF points[] = {
        {x + w * 0.28f, y + h * 0.18f}, {x + w * 0.82f, y + h * 0.50f},
        {x + w * 0.28f, y + h * 0.82f}};
    Gdiplus::SolidBrush brush(gp(color));
    g.FillPolygon(&brush, points, 3);
}

inline void drawRefresh(Gdiplus::Graphics& g, const RECT& r, COLORREF color) {
    const float x = float(r.left), y = float(r.top), w = float(r.right - r.left),
        h = float(r.bottom - r.top);
    Gdiplus::Pen pen(gp(color), std::max(1.4f, h / 10));
    pen.SetStartCap(Gdiplus::LineCapRound);
    pen.SetEndCap(Gdiplus::LineCapRound);
    g.DrawArc(&pen, Gdiplus::RectF(x + w * 0.18f, y + h * 0.18f, w * 0.64f, h * 0.64f),
        35.0f, 285.0f);
    Gdiplus::PointF arrow[] = {{x + w * 0.80f, y + h * 0.16f}, {x + w * 0.82f, y + h * 0.48f},
        {x + w * 0.52f, y + h * 0.34f}};
    Gdiplus::SolidBrush brush(gp(color));
    g.FillPolygon(&brush, arrow, 3);
}

inline void drawFolder(Gdiplus::Graphics& g, const RECT& r, COLORREF color) {
    const float x = float(r.left), y = float(r.top), w = float(r.right - r.left),
        h = float(r.bottom - r.top);
    Gdiplus::Pen pen(gp(color), std::max(1.3f, h / 10));
    pen.SetLineJoin(Gdiplus::LineJoinRound);
    Gdiplus::GraphicsPath path;
    path.AddLine(x + w * 0.12f, y + h * 0.30f, x + w * 0.42f, y + h * 0.30f);
    path.AddLine(x + w * 0.42f, y + h * 0.30f, x + w * 0.52f, y + h * 0.42f);
    path.AddLine(x + w * 0.52f, y + h * 0.42f, x + w * 0.90f, y + h * 0.42f);
    path.AddLine(x + w * 0.90f, y + h * 0.42f, x + w * 0.90f, y + h * 0.82f);
    path.AddLine(x + w * 0.90f, y + h * 0.82f, x + w * 0.10f, y + h * 0.82f);
    path.AddLine(x + w * 0.10f, y + h * 0.82f, x + w * 0.10f, y + h * 0.30f);
    path.CloseFigure();
    g.DrawPath(&pen, &path);
}

inline void drawLink(Gdiplus::Graphics& g, const RECT& r, COLORREF color) {
    const float x = float(r.left), y = float(r.top), w = float(r.right - r.left),
        h = float(r.bottom - r.top);
    Gdiplus::Pen pen(gp(color), std::max(1.3f, h / 10));
    pen.SetStartCap(Gdiplus::LineCapRound);
    pen.SetEndCap(Gdiplus::LineCapRound);
    g.DrawArc(&pen, Gdiplus::RectF(x + w * 0.08f, y + h * 0.44f, w * 0.46f, h * 0.42f),
        270.0f, 180.0f);
    g.DrawArc(&pen, Gdiplus::RectF(x + w * 0.48f, y + h * 0.14f, w * 0.44f, h * 0.42f),
        90.0f, 180.0f);
    g.DrawLine(&pen, Gdiplus::PointF(x + w * 0.42f, y + h * 0.58f),
        Gdiplus::PointF(x + w * 0.60f, y + h * 0.42f));
}

inline void drawMonitor(Gdiplus::Graphics& g, const RECT& r, COLORREF color, float width) {
    const float x = float(r.left), y = float(r.top), w = float(r.right - r.left),
        h = float(r.bottom - r.top);
    Gdiplus::Pen pen(gp(color), width);
    pen.SetLineJoin(Gdiplus::LineJoinRound);
    Gdiplus::GraphicsPath screen;
    const float sx = x + w * 0.14f, sy = y + h * 0.18f;
    const float sw = w * 0.72f, sh = h * 0.48f;
    screen.AddArc(sx, sy, sw * 0.12f, sw * 0.12f, 180, 90);
    screen.AddArc(sx + sw * 0.88f, sy, sw * 0.12f, sw * 0.12f, 270, 90);
    screen.AddArc(sx + sw * 0.88f, sy + sh * 0.82f, sw * 0.12f, sh * 0.18f, 0, 90);
    screen.AddArc(sx, sy + sh * 0.82f, sw * 0.12f, sh * 0.18f, 90, 90);
    screen.CloseFigure();
    g.DrawPath(&pen, &screen);
    g.DrawLine(&pen, Gdiplus::PointF(x + w * 0.40f, y + h * 0.78f),
        Gdiplus::PointF(x + w * 0.60f, y + h * 0.78f));
    g.DrawLine(&pen, Gdiplus::PointF(x + w * 0.50f, y + h * 0.67f),
        Gdiplus::PointF(x + w * 0.50f, y + h * 0.78f));
    for (int i = 0; i < 4; ++i) {
        const float bx = x + w * (0.30f + i * 0.14f);
        const float bh = h * (0.13f + i * 0.06f);
        g.DrawLine(&pen, Gdiplus::PointF(bx, y + h * 0.57f),
            Gdiplus::PointF(bx, y + h * 0.57f - bh));
    }
}

inline void drawAppMark(Gdiplus::Graphics& g, const RECT& r) {
    fillRound(g, r, std::max(4, int(r.right - r.left) / 4), RGB(16, 27, 38));
    const int w = r.right - r.left;
    const int h = r.bottom - r.top;
    const int bar = std::max(2, w / 9);
    const int gap = std::max(1, w / 14);
    const int base = r.bottom - h / 4;
    const int heights[] = {h / 3, h / 2, h / 8};
    int x = r.left + w / 5;
    for (int i = 0; i < 3; ++i) {
        RECT barRect{x, base - heights[i], x + bar, base};
        fillRound(g, barRect, bar / 2, RGB(52, 211, 153));
        x += bar + gap;
    }
}

inline int CALLBACK fontEnumProc(const LOGFONTW*, const TEXTMETRICW*, DWORD, LPARAM data) {
    *reinterpret_cast<bool*>(data) = true;
    return 0;
}

inline bool hasFont(const wchar_t* face) {
    LOGFONTW lf{};
    lf.lfCharSet = DEFAULT_CHARSET;
    wcsncpy_s(lf.lfFaceName, face, _TRUNCATE);
    bool found = false;
    HDC dc = GetDC(nullptr);
    if (dc) {
        EnumFontFamiliesExW(dc, &lf, fontEnumProc, reinterpret_cast<LPARAM>(&found), 0);
        ReleaseDC(nullptr, dc);
    }
    return found;
}

struct Fonts {
    HFONT title{};
    HFONT subtitle{};
    HFONT cardTitle{};
    HFONT body{};
    HFONT bodyStrong{};
    HFONT smallFont{};
    HFONT smallStrongFont{};
    HFONT button{};
    HFONT buttonSmall{};
    HFONT fps{};
    HFONT emptyTitle{};

    void destroy() {
        for (HFONT* font : {&title, &subtitle, &cardTitle, &body, &bodyStrong, &smallFont,
                 &smallStrongFont, &button, &buttonSmall, &fps, &emptyTitle}) {
            if (*font) DeleteObject(*font);
            *font = nullptr;
        }
    }

    static HFONT createFont(const wchar_t* face, int pointTenths, int weight, UINT dpi) {
        LOGFONTW lf{};
        lf.lfHeight = -MulDiv(pointTenths, int(dpi), 720);
        lf.lfWeight = weight;
        lf.lfCharSet = DEFAULT_CHARSET;
        lf.lfQuality = CLEARTYPE_QUALITY;
        lf.lfPitchAndFamily = DEFAULT_PITCH | FF_DONTCARE;
        wcsncpy_s(lf.lfFaceName, face, _TRUNCATE);
        return CreateFontIndirectW(&lf);
    }

    void create(UINT dpi, bool chinese) {
        destroy();
        const wchar_t* textFace = chinese ? L"Microsoft YaHei UI" :
            (hasFont(L"Segoe UI Variable Text") ? L"Segoe UI Variable Text" : L"Segoe UI");
        const wchar_t* displayFace = chinese ? L"Microsoft YaHei UI" :
            (hasFont(L"Segoe UI Variable Display") ? L"Segoe UI Variable Display" : textFace);
        title = createFont(displayFace, 170, FW_SEMIBOLD, dpi);
        subtitle = createFont(textFace, 92, FW_NORMAL, dpi);
        cardTitle = createFont(displayFace, 116, FW_SEMIBOLD, dpi);
        body = createFont(textFace, 94, FW_NORMAL, dpi);
        bodyStrong = createFont(textFace, 94, FW_SEMIBOLD, dpi);
        smallFont = createFont(textFace, 86, FW_NORMAL, dpi);
        smallStrongFont = createFont(textFace, 86, FW_SEMIBOLD, dpi);
        button = createFont(textFace, 96, FW_SEMIBOLD, dpi);
        buttonSmall = createFont(textFace, 88, FW_SEMIBOLD, dpi);
        fps = createFont(textFace, 108, FW_SEMIBOLD, dpi);
        emptyTitle = createFont(displayFace, 136, FW_SEMIBOLD, dpi);
    }
};

inline HRESULT dwmSet(HWND hwnd, DWORD attribute, const void* value, DWORD size) {
    using Fn = HRESULT(WINAPI*)(HWND, DWORD, LPCVOID, DWORD);
    static HMODULE module = LoadLibraryW(L"dwmapi.dll");
    static Fn fn = module ? reinterpret_cast<Fn>(
        GetProcAddress(module, "DwmSetWindowAttribute")) : nullptr;
    return fn ? fn(hwnd, attribute, value, size) : E_NOTIMPL;
}

inline void clearWindowTheme(HWND hwnd) {
    using Fn = HRESULT(WINAPI*)(HWND, LPCWSTR, LPCWSTR);
    static HMODULE module = LoadLibraryW(L"uxtheme.dll");
    static Fn fn = module ? reinterpret_cast<Fn>(
        GetProcAddress(module, "SetWindowTheme")) : nullptr;
    if (fn) fn(hwnd, L"", L"");
}

inline void applyWindowFrame(HWND hwnd) {
    const int corner = 2; // DWMWCP_ROUND
    dwmSet(hwnd, 33, &corner, sizeof(corner));
    SetWindowPos(hwnd, nullptr, 0, 0, 0, 0,
        SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
}

} // namespace ui
