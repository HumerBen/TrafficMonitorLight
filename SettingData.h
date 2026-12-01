#pragma once

#include <string>
#include <windows.h>

struct SettingData
{
    int dark_brightness{ 85 };
    int light_brightness{ 100 };
    int light_theme{ 0 };
    std::wstring indicator_text{ L"题" };

    COLORREF dark_color{ RGB(0xD7, 0xD7, 0xD7) };
    COLORREF light_color{ RGB(0x3C, 0x3C, 0x3C) };

    LOGFONTW font{};
    bool font_set{ false };
    int font_point{ 10 };   // 字号（pt），与 ChooseFont 的 iPointSize/10 对应

    SettingData()
    {
        ZeroMemory(&font, sizeof(font));
        wcscpy_s(font.lfFaceName, L"微软雅黑");
        font.lfHeight = -MulDiv(10, 96, 72);
        font.lfWeight = FW_BOLD;
        font.lfCharSet = DEFAULT_CHARSET;
    }
};
