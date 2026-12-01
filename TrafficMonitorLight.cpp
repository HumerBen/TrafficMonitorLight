#include "pch.h"
#include "TrafficMonitorLight.h"
#include "ConfigManager.h"
#include "OptionsDlg.h"
#include "SwitchLogic.h"
#include "version.h"

CTrafficMonitorLightPlugin CTrafficMonitorLightPlugin::m_instance;
std::atomic<int> CTrafficMonitorLightPlugin::m_light{ 0 };
std::atomic<bool> CTrafficMonitorLightPlugin::m_busy{ false };

CTrafficMonitorLightPlugin::CTrafficMonitorLightPlugin() = default;

CTrafficMonitorLightPlugin::~CTrafficMonitorLightPlugin()
{
    SaveConfig();
}

CTrafficMonitorLightPlugin& CTrafficMonitorLightPlugin::Instance()
{
    return m_instance;
}

IPluginItem* CTrafficMonitorLightPlugin::GetItem(int index)
{
    return index == 0 ? &m_item : nullptr;
}

void CTrafficMonitorLightPlugin::DataRequired()
{
    const int light = m_light.load();
    swprintf_s(m_item.m_value, 64, light ? L"☀ 浅色" : L"☾ 深色");
}

ITMPlugin::OptionReturn CTrafficMonitorLightPlugin::ShowOptionsDialog(void* hParent)
{
    SettingData data = m_setting_data;
    std::function<void(const SettingData&)> apply = [this](const SettingData& value) {
        ApplySettings(value);
    };
    bool changed = OptionsDlg::Show(hParent, data, apply);
    if (changed)
    {
        ApplySettings(data);
        return ITMPlugin::OR_OPTION_CHANGED;
    }
    return ITMPlugin::OR_OPTION_UNCHANGED;
}

const wchar_t* CTrafficMonitorLightPlugin::GetInfo(PluginInfoIndex index)
{
    switch (index)
    {
    case TMI_NAME:
        return L"主题切换";
    case TMI_DESCRIPTION:
        return L"点击任务栏条目切换深浅色模式并同步屏幕亮度";
    case TMI_AUTHOR:
        return L"wcmco";
    case TMI_COPYRIGHT:
        return L"Copyright (C) 2026";
    case TMI_VERSION:
        return PLUGIN_VERSION_TEXT;
    case TMI_URL:
        return L"";
    default:
        break;
    }
    return L"";
}

void CTrafficMonitorLightPlugin::OnInitialize(ITrafficMonitor* pApp)
{
    m_app = pApp;
    m_config_dir = pApp != nullptr ? pApp->GetPluginConfigDir() : L"";

    m_setting_data = ConfigManager::Load(m_config_dir);
    m_light.store(SwitchLogic::ReadLightTheme());
    m_setting_data.light_theme = m_light.load();
}

void CTrafficMonitorLightPlugin::SaveConfig() const
{
    ConfigManager::Save(m_setting_data, m_config_dir);
}

void CTrafficMonitorLightPlugin::ApplySettings(const SettingData& data)
{
    m_setting_data = data;
    m_setting_data.light_theme = m_light.load();
    SaveConfig();
    DataRequired();
    ApplyBrightnessAsync();
}

namespace
{
    struct BrightnessParams
    {
        int value;
    };

    DWORD WINAPI BrightnessWorker(LPVOID lpParam)
    {
        std::unique_ptr<BrightnessParams> params(static_cast<BrightnessParams*>(lpParam));
        if (!SwitchLogic::SetBuiltInBrightness(params->value))
            OutputDebugStringW(L"[TrafficMonitorLight] 应用亮度失败：未找到可用的 WMI 亮度接口。\n");
        return 0;
    }
}

void CTrafficMonitorLightPlugin::ApplyBrightnessAsync()
{
    const int light = m_light.load();
    const int value = light ? m_setting_data.light_brightness : m_setting_data.dark_brightness;
    auto* params = new BrightnessParams{ value };
    HANDLE thread = CreateThread(nullptr, 0, BrightnessWorker, params, 0, nullptr);
    if (thread == nullptr)
        delete params;
    else
        CloseHandle(thread);
}

void CTrafficMonitorLightPlugin::SaveTheme(int light)
{
    m_setting_data.light_theme = light;
    SaveConfig();
}

void* CTrafficMonitorLightPlugin::GetPluginIcon()
{
    HMODULE module = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
        GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
        reinterpret_cast<LPCWSTR>(&TMPluginGetInstance), &module);
    return reinterpret_cast<void*>(LoadImageW(module, MAKEINTRESOURCEW(IDI_ICON1),
        IMAGE_ICON, 16, 16, LR_SHARED));
}

ITMPlugin* TMPluginGetInstance()
{
    return &CTrafficMonitorLightPlugin::Instance();
}
