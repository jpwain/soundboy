#pragma once

#include <windows.h>
#include <string>
#include <vector>

namespace soundboy {
struct HoldChoice {
    std::wstring label;
    int key;
};

inline std::vector<HoldChoice> holdChoices() {
    std::vector<HoldChoice> choices{
        {L"Mouse 4", VK_XBUTTON1}, {L"Mouse 5", VK_XBUTTON2},
        {L"Middle mouse", VK_MBUTTON}, {L"Left Alt", VK_LMENU}, {L"Right Alt", VK_RMENU},
        {L"Left Ctrl", VK_LCONTROL}, {L"Right Ctrl", VK_RCONTROL},
        {L"Left Shift", VK_LSHIFT}, {L"Right Shift", VK_RSHIFT},
        {L"Caps Lock", VK_CAPITAL}, {L"Space", VK_SPACE}, {L"Tab", VK_TAB},
        {L"Insert", VK_INSERT}, {L"Home", VK_HOME}, {L"End", VK_END},
        {L"Page Up", VK_PRIOR}, {L"Page Down", VK_NEXT},
        {L"Up", VK_UP}, {L"Down", VK_DOWN}, {L"Left", VK_LEFT}, {L"Right", VK_RIGHT}
    };
    for (int ch = 'A'; ch <= 'Z'; ++ch) choices.push_back({std::wstring(1, wchar_t(ch)), ch});
    for (int i = 0; i < 10; ++i) {
        choices.push_back({std::to_wstring(i), '0' + i});
        choices.push_back({L"Num " + std::to_wstring(i), VK_NUMPAD0 + i});
    }
    for (int i = 0; i < 24; ++i) choices.push_back({L"F" + std::to_wstring(i + 1), VK_F1 + i});
    return choices;
}

// Keep standard button semantics, accessible names, tab navigation and
// a visible focus rectangle. Text and colour both indicate activity.
inline void drawPad(const DRAWITEMSTRUCT& item, const std::wstring& title, const std::wstring& name,
                    const std::wstring& level, bool selected, bool lit, bool loaded) {
    HDC dc = item.hDC;
    const int saved = SaveDC(dc);
    const bool pressed = (item.itemState & ODS_SELECTED) != 0;
    const auto fill = pressed ? RGB(11, 84, 78) : lit ? RGB(0, 120, 100) :
                      selected ? RGB(25, 62, 107) : loaded ? RGB(43, 54, 72) : RGB(231, 235, 241);
    const bool dark = pressed || lit || selected || loaded;
    RECT r = item.rcItem;
    const int unit = (r.bottom - r.top) / 12;
    SetDCBrushColor(dc, fill);
    FillRect(dc, &r, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
    if (selected) {
        RECT stripe = r;
        stripe.right = stripe.left + unit;
        SetDCBrushColor(dc, RGB(82, 222, 197));
        FillRect(dc, &stripe, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
    }
    if (item.itemState & ODS_FOCUS) {
        InflateRect(&r, -2, -2);
        DrawFocusRect(dc, &r);
    }
    SetBkMode(dc, TRANSPARENT);
    auto font = reinterpret_cast<HFONT>(SendMessageW(item.hwndItem, WM_GETFONT, 0, 0));
    if (font) SelectObject(dc, font);
    InflateRect(&r, -unit, -unit);
    const LONG height = (r.bottom - r.top) / 3;
    auto line = [&](int index, const std::wstring& value, COLORREF color) {
        RECT row{r.left, r.top + index * height, r.right, r.top + (index + 1) * height};
        SetTextColor(dc, color);
        DrawTextW(dc, value.c_str(), -1, &row,
                  DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
    };
    const auto muted = dark ? RGB(200, 223, 242) : RGB(70, 82, 102);
    line(0, title, muted);
    line(1, name, dark ? RGB(255, 255, 255) : RGB(42, 53, 69));
    line(2, lit ? L"HIT" : level, muted);
    RestoreDC(dc, saved);
}
}
