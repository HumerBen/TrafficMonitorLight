#include "pch.h"
#include "SwitchLogic.h"

#include <wbemidl.h>
#include <objbase.h>

namespace
{
    constexpr const wchar_t* kPersonalizeKey =
        L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize";

    int ReadDwordDefault(const wchar_t* name, int default_value)
    {
        DWORD value = 0;
        DWORD size = sizeof(value);
        LSTATUS ret = RegGetValueW(HKEY_CURRENT_USER, kPersonalizeKey, name,
            RRF_RT_REG_DWORD, nullptr, &value, &size);
        if (ret != ERROR_SUCCESS)
            return default_value;
        return value ? 1 : 0;
    }

    bool WriteDword(const wchar_t* name, int value)
    {
        HKEY key = nullptr;
        if (RegOpenKeyExW(HKEY_CURRENT_USER, kPersonalizeKey, 0, KEY_SET_VALUE, &key) != ERROR_SUCCESS)
            return false;
        DWORD data = static_cast<DWORD>(value);
        LSTATUS ret = RegSetValueExW(key, name, 0, REG_DWORD,
            reinterpret_cast<const BYTE*>(&data), sizeof(data));
        RegCloseKey(key);
        return ret == ERROR_SUCCESS;
    }
}

namespace SwitchLogic
{
    int ReadLightTheme()
    {
        return ReadDwordDefault(L"SystemUsesLightTheme", 1);
    }

    void ApplyTheme(int light)
    {
        WriteDword(L"SystemUsesLightTheme", light);
        WriteDword(L"AppsUseLightTheme", light);

        DWORD_PTR result = 0;
        SendMessageTimeoutW(HWND_BROADCAST, WM_SETTINGCHANGE, 0,
            reinterpret_cast<LPARAM>(L"ImmersiveColorSet"),
            SMTO_ABORTIFHUNG, 5000, &result);
    }

    bool SetBuiltInBrightness(int percent)
    {
        percent = (std::max)(0, (std::min)(100, percent));

        HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        bool need_uninit = (hr == S_OK || hr == S_FALSE);
        if (!need_uninit)
            return false;

        bool ok = false;
        IWbemLocator* locator = nullptr;
        IWbemServices* services = nullptr;
        IEnumWbemClassObject* enumerator = nullptr;

        do
        {
            hr = CoCreateInstance(CLSID_WbemLocator, nullptr, CLSCTX_INPROC_SERVER,
                IID_IWbemLocator, reinterpret_cast<void**>(&locator));
            if (FAILED(hr))
                break;

            BSTR namespace_path = SysAllocString(L"ROOT\\WMI");
            hr = locator->ConnectServer(namespace_path, nullptr, nullptr, nullptr, 0,
                nullptr, nullptr, &services);
            SysFreeString(namespace_path);
            if (FAILED(hr))
                break;

            hr = CoSetProxyBlanket(services, RPC_C_AUTHN_DEFAULT, RPC_C_AUTHZ_DEFAULT,
                nullptr, RPC_C_AUTHN_LEVEL_CALL, RPC_C_IMP_LEVEL_IMPERSONATE,
                nullptr, EOAC_NONE);
            if (FAILED(hr))
                break;

            BSTR query = SysAllocString(L"SELECT * FROM WmiMonitorBrightnessMethods");
            BSTR language = SysAllocString(L"WQL");
            hr = services->ExecQuery(language, query,
                WBEM_FLAG_FORWARD_ONLY | WBEM_FLAG_RETURN_IMMEDIATELY, nullptr, &enumerator);
            SysFreeString(language);
            SysFreeString(query);
            if (FAILED(hr))
                break;

            IWbemClassObject* method_in = nullptr;
            BSTR class_name = SysAllocString(L"WmiMonitorBrightnessMethods");
            hr = services->GetObject(class_name, 0, nullptr, &method_in, nullptr);
            SysFreeString(class_name);
            if (FAILED(hr))
                break;

            IWbemClassObject* params_def = nullptr;
            IWbemClassObject* method_out_def = nullptr;
            BSTR method_name = SysAllocString(L"WmiSetBrightness");
            hr = method_in->GetMethod(method_name, 0, &params_def, &method_out_def);
            SysFreeString(method_name);
            if (method_out_def != nullptr)
                method_out_def->Release();
            if (FAILED(hr))
            {
                OutputDebugStringW(L"[TrafficMonitorLight] WMI GetMethod failed.\n");
                method_in->Release();
                break;
            }

            IWbemClassObject* params = nullptr;
            hr = params_def->SpawnInstance(0, &params);
            params_def->Release();
            if (FAILED(hr))
            {
                OutputDebugStringW(L"[TrafficMonitorLight] WMI SpawnInstance failed.\n");
                method_in->Release();
                break;
            }

            VARIANT v_timeout;
            VariantInit(&v_timeout);
            v_timeout.vt = VT_I4;   // WMI 的 uint32 参数在 VARIANT 中必须用 VT_I4
            v_timeout.lVal = 1;
            params->Put(L"Timeout", 0, &v_timeout, 0);

            VARIANT v_brightness;
            VariantInit(&v_brightness);
            v_brightness.vt = VT_UI1;
            v_brightness.bVal = static_cast<BYTE>(percent);
            params->Put(L"Brightness", 0, &v_brightness, 0);

            IWbemClassObject* instances[1] = { nullptr };
            ULONG returned = 0;
            while (SUCCEEDED(enumerator->Next(WBEM_INFINITE, 1, instances, &returned)) && returned > 0)
            {
                IWbemClassObject* instance = instances[0];
                VARIANT v_path;
                VariantInit(&v_path);
                if (SUCCEEDED(instance->Get(L"__RELPATH", 0, &v_path, nullptr, nullptr)) &&
                    v_path.vt == VT_BSTR && v_path.bstrVal != nullptr)
                {
                    IWbemClassObject* out = nullptr;
                    BSTR m = SysAllocString(L"WmiSetBrightness");
                    HRESULT hr_exec = services->ExecMethod(v_path.bstrVal, m, 0, nullptr,
                        params, &out, nullptr);
                    SysFreeString(m);
                    if (SUCCEEDED(hr_exec))
                        ok = true;
                    if (out != nullptr)
                        out->Release();
                }
                VariantClear(&v_path);
                instance->Release();
                instances[0] = nullptr;
            }

            params->Release();
            method_in->Release();
        } while (false);

        if (enumerator != nullptr)
            enumerator->Release();
        if (services != nullptr)
            services->Release();
        if (locator != nullptr)
            locator->Release();
        CoUninitialize();

        OutputDebugStringW(ok ? L"[TrafficMonitorLight] Brightness via WMI OK.\n"
                              : L"[TrafficMonitorLight] WMI brightness unavailable.\n");
        return ok;
    }
}
