#pragma once

#include "PluginInterface.h"
#include "SettingData.h"
#include "TrafficMonitorLightItem.h"
#include <string>

class CTrafficMonitorLightPlugin : public ITMPlugin
{
private:
    CTrafficMonitorLightPlugin();
    ~CTrafficMonitorLightPlugin();

public:
    static CTrafficMonitorLightPlugin& Instance();

    virtual IPluginItem* GetItem(int index) override;
    virtual void DataRequired() override;
    virtual ITMPlugin::OptionReturn ShowOptionsDialog(void* hParent) override;
    virtual const wchar_t* GetInfo(PluginInfoIndex index) override;
    virtual void OnInitialize(ITrafficMonitor* pApp) override;
    virtual void* GetPluginIcon() override;

    void SaveConfig() const;
    void ApplySettings(const SettingData& data);
    void SaveTheme(int light);
    void ApplyBrightnessAsync();
    const SettingData& Settings() const { return m_setting_data; }
    int GetCurrentTheme() const { return m_light.load(); }

    static std::atomic<int> m_light;
    static std::atomic<bool> m_busy;

private:
    static CTrafficMonitorLightPlugin m_instance;
    CTrafficMonitorLightItem m_item;
    SettingData m_setting_data;
    std::wstring m_config_dir;
    ITrafficMonitor* m_app{ nullptr };
};

#ifdef __cplusplus
extern "C" {
#endif
    __declspec(dllexport) ITMPlugin* TMPluginGetInstance();
#ifdef __cplusplus
}
#endif
