#include "pch.h"
#include "TrafficMonitorLightItem.h"
#include "TrafficMonitorLight.h"
#include "OptionsDlg.h"
#include "SwitchLogic.h"

namespace
{
    struct WorkerParams
    {
        int target_theme;
        int dark_brightness;
        int light_brightness;
    };

    DWORD WINAPI SwitchWorker(LPVOID lpParam)
    {
        std::unique_ptr<WorkerParams> params(static_cast<WorkerParams*>(lpParam));

        CTrafficMonitorLightPlugin& plugin = CTrafficMonitorLightPlugin::Instance();
        if (params->target_theme >= 0)
            SwitchLogic::ApplyTheme(params->target_theme);
        else
            SwitchLogic::ApplyTheme(1 - SwitchLogic::ReadLightTheme());

        const int applied = SwitchLogic::ReadLightTheme();
        const int brightness = applied ? params->light_brightness : params->dark_brightness;
        const bool brightness_ok = SwitchLogic::SetBuiltInBrightness(brightness);

        plugin.SaveTheme(applied);
        CTrafficMonitorLightPlugin::m_light.store(applied);

        if (!brightness_ok)
            OutputDebugStringW(L"[TrafficMonitorLight] 未找到可用的内置屏亮度接口（WMI），仅切换主题。\n");

        CTrafficMonitorLightPlugin::m_busy.store(false);
        return 0;
    }

    void StartSwitchWorker(int target_theme)
    {
        const SettingData& settings = CTrafficMonitorLightPlugin::Instance().Settings();
        bool expected = false;
        if (!CTrafficMonitorLightPlugin::m_busy.compare_exchange_strong(expected, true))
            return;

        auto* params = new WorkerParams{ target_theme, settings.dark_brightness, settings.light_brightness };
        HANDLE thread = CreateThread(nullptr, 0, SwitchWorker, params, 0, nullptr);
        if (thread == nullptr)
        {
            delete params;
            CTrafficMonitorLightPlugin::m_busy.store(false);
        }
        else
        {
            CloseHandle(thread);
        }
    }

    enum MenuCommand
    {
        CMD_DARK = 1,
        CMD_LIGHT = 2,
        CMD_SETTINGS = 3
    };

    void PopupMenu(HWND hwnd, int x, int y)
    {
        HMENU menu = CreatePopupMenu();
        AppendMenuW(menu, MF_STRING, CMD_DARK, L"切换到深色");
        AppendMenuW(menu, MF_STRING, CMD_LIGHT, L"切换到浅色");
        AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
        AppendMenuW(menu, MF_STRING, CMD_SETTINGS, L"设置...");

        POINT pt{ x, y };
        ClientToScreen(hwnd, &pt);
        UINT cmd = TrackPopupMenuEx(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON,
            pt.x, pt.y, hwnd, nullptr);
        DestroyMenu(menu);

        if (cmd == CMD_DARK || cmd == CMD_LIGHT)
            StartSwitchWorker(cmd == CMD_LIGHT ? 1 : 0);
        else if (cmd == CMD_SETTINGS)
            CTrafficMonitorLightPlugin::Instance().ShowOptionsDialog(hwnd);
    }

}

const wchar_t* CTrafficMonitorLightItem::GetItemName() const
{
    return L"主题切换";
}

const wchar_t* CTrafficMonitorLightItem::GetItemId() const
{
    return L"TMLightTheme01";
}

const wchar_t* CTrafficMonitorLightItem::GetItemLableText() const
{
    return L"";
}

const wchar_t* CTrafficMonitorLightItem::GetItemValueText() const
{
    const SettingData& settings = CTrafficMonitorLightPlugin::Instance().Settings();
    return settings.indicator_text.empty() ? L"题" : settings.indicator_text.c_str();
}

const wchar_t* CTrafficMonitorLightItem::GetItemValueSampleText() const
{
    return L"题";
}

bool CTrafficMonitorLightItem::IsCustomDraw() const
{
    return true;
}

int CTrafficMonitorLightItem::GetItemWidthEx(void* hDC) const
{
    HDC dc = reinterpret_cast<HDC>(hDC);
    const SettingData& settings = CTrafficMonitorLightPlugin::Instance().Settings();
    const wchar_t* text = settings.indicator_text.empty() ? L"题" : settings.indicator_text.c_str();

    int text_width = 16;
    if (dc != nullptr)
    {
        HFONT font = CreateFontIndirectW(&settings.font);
        HGDIOBJ old_font = SelectObject(dc, font);
        SIZE size{};
        if (GetTextExtentPoint32W(dc, text, static_cast<int>(wcslen(text)), &size))
            text_width = static_cast<int>(size.cx);
        SelectObject(dc, old_font);
        DeleteObject(font);
    }
    return (std::max)(24, text_width + 12);
}

void CTrafficMonitorLightItem::DrawItem(void* hDC, int x, int y, int w, int h, bool dark_mode)
{
    HDC dc = reinterpret_cast<HDC>(hDC);
    if (dc == nullptr)
        return;

    static bool logged = false;
    if (!logged)
    {
        OutputDebugStringW(L"[TrafficMonitorLight] DrawItem called.\n");
        logged = true;
    }

    const SettingData& settings = CTrafficMonitorLightPlugin::Instance().Settings();
    std::wstring text = settings.indicator_text.empty() ? L"题" : settings.indicator_text;

    // 按配置的字体与颜色绘制，模仿官方输入法状态插件
    HFONT font = CreateFontIndirectW(&settings.font);
    HGDIOBJ old_font = SelectObject(dc, font);

    const COLORREF text_color = dark_mode ? settings.dark_color : settings.light_color;

    // 不画边框，在分配给显示项的矩形区域内完整绘制文字
    RECT rect{ x, y, x + w, y + h };
    int old_mode = SetBkMode(dc, TRANSPARENT);
    COLORREF old_color = SetTextColor(dc, text_color);
    DrawTextW(dc, text.c_str(), -1, &rect, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    SetTextColor(dc, old_color);
    SetBkMode(dc, old_mode);

    SelectObject(dc, old_font);
    DeleteObject(font);
}

int CTrafficMonitorLightItem::OnMouseEvent(MouseEventType type, int x, int y, void* hWnd, int flag)
{
    UNREFERENCED_PARAMETER(flag);

    HWND hwnd = reinterpret_cast<HWND>(hWnd);

    if (type == MT_DBCLICKED)
    {
        StartSwitchWorker(-1);
        return 1;
    }

    if (type == MT_LCLICKED)
    {
        // 单击不动作，交回主程序
        return 0;
    }

    if (type == MT_RCLICKED)
    {
        if (hwnd != nullptr)
            PopupMenu(hwnd, x, y);
        return 1;
    }
    return 0;
}
