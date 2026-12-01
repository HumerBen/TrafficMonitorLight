#include "pch.h"
#include "ConfigManager.h"

namespace
{
    constexpr const wchar_t* kSection = L"ThemeSwitch";
    constexpr const wchar_t* kFile = L"TrafficMonitorLight.ini";
    constexpr int kDefaultInt = -65535;

    std::wstring BytesToHex(const void* data, size_t size)
    {
        const BYTE* bytes = static_cast<const BYTE*>(data);
        std::wstring out;
        wchar_t buf[4];
        for (size_t i = 0; i < size; ++i)
        {
            swprintf_s(buf, 4, L"%02X", bytes[i]);
            out += buf;
        }
        return out;
    }

    bool HexToBytes(const std::wstring& hex, void* out, size_t size)
    {
        if (hex.size() != size * 2)
            return false;
        BYTE* bytes = static_cast<BYTE*>(out);
        for (size_t i = 0; i < size; ++i)
        {
            unsigned int v = 0;
            if (swscanf_s(hex.substr(i * 2, 2).c_str(), L"%02X", &v) != 1)
                return false;
            bytes[i] = static_cast<BYTE>(v);
        }
        return true;
    }

    std::wstring RgbToHex(COLORREF c)
    {
        wchar_t buf[16];
        swprintf_s(buf, 16, L"%02X%02X%02X", GetRValue(c), GetGValue(c), GetBValue(c));
        return buf;
    }

    COLORREF HexToRgb(const std::wstring& s, COLORREF fallback)
    {
        const wchar_t* p = s.c_str();
        if (s.size() > 0 && s[0] == L'#')
            p = s.c_str() + 1;
        unsigned int r = 0, g = 0, b = 0;
        if (swscanf_s(p, L"%02X%02X%02X", &r, &g, &b) != 3)
            return fallback;
        return RGB(static_cast<BYTE>(r), static_cast<BYTE>(g), static_cast<BYTE>(b));
    }
}

std::wstring ConfigManager::DllDirectory()
{
    HMODULE module = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
        GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
        reinterpret_cast<LPCWSTR>(&ConfigManager::Load), &module);

    wchar_t path[MAX_PATH]{};
    DWORD len = GetModuleFileNameW(module, path, MAX_PATH);
    std::wstring full(len ? path : L"");
    size_t pos = full.find_last_of(L"\\/");
    return pos == std::wstring::npos ? std::wstring() : full.substr(0, pos);
}

std::wstring ConfigManager::BuildPath(const std::wstring& dir)
{
    if (dir.empty())
        return kFile;
    return dir + L"\\" + kFile;
}

std::wstring ConfigManager::EncodeText(const std::wstring& text)
{
    std::wstring out;
    wchar_t buf[16];
    for (wchar_t ch : text)
    {
        swprintf_s(buf, 16, L"%04X", static_cast<unsigned int>(ch));
        out += buf;
    }
    return out;
}

std::wstring ConfigManager::DecodeText(const std::wstring& hex)
{
    std::wstring out;
    for (size_t i = 0; i + 4 <= hex.size(); i += 4)
    {
        unsigned int value = 0;
        if (swscanf_s(hex.substr(i, 4).c_str(), L"%04X", &value) == 1 && value != 0)
            out += static_cast<wchar_t>(value);
    }
    return out;
}

SettingData ConfigManager::ReadFromFile(const std::wstring& path, bool& found)
{
    SettingData data;
    found = false;

    int v = GetPrivateProfileIntW(kSection, L"DarkBrightness", kDefaultInt, path.c_str());
    if (v != kDefaultInt)
    {
        data.dark_brightness = (std::max)(0, (std::min)(100, v));
        found = true;
    }
    v = GetPrivateProfileIntW(kSection, L"LightBrightness", kDefaultInt, path.c_str());
    if (v != kDefaultInt)
    {
        data.light_brightness = (std::max)(0, (std::min)(100, v));
        found = true;
    }
    v = GetPrivateProfileIntW(kSection, L"LightTheme", kDefaultInt, path.c_str());
    if (v != kDefaultInt)
    {
        data.light_theme = v ? 1 : 0;
        found = true;
    }

    wchar_t buf[1024]{};
    if (GetPrivateProfileStringW(kSection, L"IndicatorText", L"", buf, 1024, path.c_str()) > 0)
    {
        std::wstring text = DecodeText(buf);
        if (!text.empty())
        {
            data.indicator_text = text.substr(0, 8);
            found = true;
        }
    }
    if (GetPrivateProfileStringW(kSection, L"DarkColor", L"", buf, 1024, path.c_str()) > 0)
    {
        data.dark_color = HexToRgb(buf, data.dark_color);
        found = true;
    }
    if (GetPrivateProfileStringW(kSection, L"LightColor", L"", buf, 1024, path.c_str()) > 0)
    {
        data.light_color = HexToRgb(buf, data.light_color);
        found = true;
    }
    if (GetPrivateProfileStringW(kSection, L"Font", L"", buf, 1024, path.c_str()) > 0)
    {
        LOGFONTW font{};
        if (HexToBytes(buf, &font, sizeof(font)))
        {
            data.font = font;
            data.font_set = true;
            found = true;
        }
    }
    v = GetPrivateProfileIntW(kSection, L"FontPoint", kDefaultInt, path.c_str());
    if (v != kDefaultInt)
    {
        data.font_point = (std::max)(1, (std::min)(72, v));
        found = true;
    }
    return data;
}

bool ConfigManager::WriteToFile(const std::wstring& path, const SettingData& data)
{
    wchar_t buf[32]{};
    swprintf_s(buf, L"%d", data.dark_brightness);
    WritePrivateProfileStringW(kSection, L"DarkBrightness", buf, path.c_str());
    swprintf_s(buf, L"%d", data.light_brightness);
    WritePrivateProfileStringW(kSection, L"LightBrightness", buf, path.c_str());
    swprintf_s(buf, L"%d", data.light_theme);
    WritePrivateProfileStringW(kSection, L"LightTheme", buf, path.c_str());
    WritePrivateProfileStringW(kSection, L"IndicatorText", EncodeText(data.indicator_text).c_str(), path.c_str());
    WritePrivateProfileStringW(kSection, L"DarkColor", RgbToHex(data.dark_color).c_str(), path.c_str());
    WritePrivateProfileStringW(kSection, L"LightColor", RgbToHex(data.light_color).c_str(), path.c_str());
    if (data.font_set)
        WritePrivateProfileStringW(kSection, L"Font", BytesToHex(&data.font, sizeof(data.font)).c_str(), path.c_str());
    swprintf_s(buf, L"%d", data.font_point);
    WritePrivateProfileStringW(kSection, L"FontPoint", buf, path.c_str());

    return GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES;
}

SettingData ConfigManager::Load(const std::wstring& app_config_dir)
{
    bool found = false;
    SettingData data = ReadFromFile(BuildPath(DllDirectory()), found);
    if (found)
        return data;

    data = ReadFromFile(BuildPath(app_config_dir), found);
    return found ? data : SettingData{};
}

bool ConfigManager::Save(const SettingData& data, const std::wstring& app_config_dir)
{
    if (WriteToFile(BuildPath(DllDirectory()), data))
        return true;
    return WriteToFile(BuildPath(app_config_dir), data);
}
