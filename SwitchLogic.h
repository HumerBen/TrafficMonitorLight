#pragma once

#include <windows.h>

namespace SwitchLogic
{
    // 读取当前 Windows 浅色/深色模式：1 浅色，0 深色
    int ReadLightTheme();

    // 写入浅色/深色模式并广播 WM_SETTINGCHANGE
    void ApplyTheme(int light);

    // 设置笔记本内置屏亮度（0-100）：仅 WMI
    bool SetBuiltInBrightness(int percent);
}
