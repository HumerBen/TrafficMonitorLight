#pragma once

#include "SettingData.h"
#include <string>

class ConfigManager
{
public:
    static SettingData Load(const std::wstring& app_config_dir);
    static bool Save(const SettingData& data, const std::wstring& app_config_dir);

private:
    static std::wstring DllDirectory();
    static std::wstring BuildPath(const std::wstring& dir);
    static SettingData ReadFromFile(const std::wstring& path, bool& found);
    static bool WriteToFile(const std::wstring& path, const SettingData& data);
    static std::wstring EncodeText(const std::wstring& text);
    static std::wstring DecodeText(const std::wstring& hex);
};
