#pragma once

#include "SettingData.h"
#include <functional>

namespace OptionsDlg
{
    // 模态显示设置对话框。返回 true 表示用户点击了确定。
    bool Show(void* parent_hwnd, SettingData& data,
        const std::function<void(const SettingData&)>& on_apply);
}
