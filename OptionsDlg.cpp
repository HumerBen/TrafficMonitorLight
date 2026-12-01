#include "pch.h"
#include "OptionsDlg.h"
#include "version.h"

namespace
{
    struct DlgContext
    {
        SettingData* data;
        const std::function<void(const SettingData&)>* on_apply;
        SettingData working;
    };

    void SetChineseTexts(HWND dlg)
    {
        SetWindowTextW(dlg, L"主题切换 - 选项");
        SetDlgItemTextW(dlg, IDC_STATIC_DARK_CAPTION, L"深色模式");
        SetDlgItemTextW(dlg, IDC_STATIC_LIGHT_CAPTION, L"浅色模式");
        SetDlgItemTextW(dlg, IDC_STATIC_DARK_CAPTION2, L"深色模式");
        SetDlgItemTextW(dlg, IDC_STATIC_LIGHT_CAPTION2, L"浅色模式");
        SetDlgItemTextW(dlg, IDC_STATIC_TEXT_COLOR_LABEL, L"文字颜色");
        SetDlgItemTextW(dlg, IDC_STATIC_INDICATOR_LABEL, L"显示文字：");
        SetDlgItemTextW(dlg, IDC_STATIC_PREVIEW_LABEL, L"预览：");
        SetDlgItemTextW(dlg, IDC_STATIC_FONT_LABEL, L"字体：");
        SetDlgItemTextW(dlg, IDC_BUTTON_RESET, L"恢复默认");
        SetDlgItemTextW(dlg, IDC_BUTTON_APPLY, L"应用");
        SetDlgItemTextW(dlg, IDOK, L"确定");
        SetDlgItemTextW(dlg, IDCANCEL, L"取消");
        SetDlgItemTextW(dlg, IDC_GROUP_BRIGHTNESS, L"屏幕亮度");
        SetDlgItemTextW(dlg, IDC_GROUP_INDICATOR, L"文字与颜色");
        SetDlgItemTextW(dlg, IDC_STATIC_VERSION, PLUGIN_VERSION_TEXT);
    }

    void ColorHex(COLORREF c, wchar_t* buf, size_t len)
    {
        swprintf_s(buf, len, L"%02X%02X%02X", GetRValue(c), GetGValue(c), GetBValue(c));
    }

    COLORREF HexRgb(const wchar_t* s)
    {
        unsigned int r = 0, g = 0, b = 0;
        if (swscanf_s(s, L"%02X%02X%02X", &r, &g, &b) == 3)
            return RGB(static_cast<BYTE>(r), static_cast<BYTE>(g), static_cast<BYTE>(b));
        return RGB(0xD7, 0xD7, 0xD7);
    }

    std::wstring FontDescription(const SettingData& data)
    {
        wchar_t buf[256];
        swprintf_s(buf, 256, L"%s  %dpt%s", data.font.lfFaceName, data.font_point,
            (data.font.lfWeight >= FW_BOLD) ? L" (粗体)" : L"");
        return buf;
    }

    void SyncControls(HWND dlg, const SettingData& data)
    {
        SendDlgItemMessageW(dlg, IDC_SLIDER_DARK_BRIGHTNESS, TBM_SETRANGE, TRUE, MAKELPARAM(0, 100));
        SendDlgItemMessageW(dlg, IDC_SLIDER_LIGHT_BRIGHTNESS, TBM_SETRANGE, TRUE, MAKELPARAM(0, 100));
        SendDlgItemMessageW(dlg, IDC_SLIDER_DARK_BRIGHTNESS, TBM_SETPOS, TRUE, data.dark_brightness);
        SendDlgItemMessageW(dlg, IDC_SLIDER_LIGHT_BRIGHTNESS, TBM_SETPOS, TRUE, data.light_brightness);
        SetDlgItemInt(dlg, IDC_EDIT_DARK_BRIGHTNESS, data.dark_brightness, FALSE);
        SetDlgItemInt(dlg, IDC_EDIT_LIGHT_BRIGHTNESS, data.light_brightness, FALSE);
        SetDlgItemTextW(dlg, IDC_EDIT_INDICATOR_TEXT, data.indicator_text.c_str());

        wchar_t buf[32];
        ColorHex(data.dark_color, buf, 32);
        SetDlgItemTextW(dlg, IDC_BUTTON_DARK_COLOR, buf);
        ColorHex(data.light_color, buf, 32);
        SetDlgItemTextW(dlg, IDC_BUTTON_LIGHT_COLOR, buf);
        SetDlgItemTextW(dlg, IDC_BUTTON_FONT, FontDescription(data).c_str());

        InvalidateRect(dlg, nullptr, TRUE);
    }

    void SyncData(HWND dlg, SettingData& data)
    {
        BOOL ok = FALSE;
        UINT dark = GetDlgItemInt(dlg, IDC_EDIT_DARK_BRIGHTNESS, &ok, FALSE);
        if (ok)
            data.dark_brightness = (std::max)(0, (std::min)(100, static_cast<int>(dark)));
        UINT light = GetDlgItemInt(dlg, IDC_EDIT_LIGHT_BRIGHTNESS, &ok, FALSE);
        if (ok)
            data.light_brightness = (std::max)(0, (std::min)(100, static_cast<int>(light)));

        wchar_t buf[64]{};
        int len = GetDlgItemTextW(dlg, IDC_EDIT_INDICATOR_TEXT, buf, 64);
        std::wstring text(buf, len > 0 ? len : 0);
        if (!text.empty())
            data.indicator_text = text.substr(0, 1);
    }

    void PickColor(HWND dlg, COLORREF& color)
    {
        CHOOSECOLOR cc{};
        static COLORREF custom[16]{};
        cc.lStructSize = sizeof(cc);
        cc.hwndOwner = dlg;
        cc.rgbResult = color;
        cc.lpCustColors = custom;
        cc.Flags = CC_FULLOPEN | CC_RGBINIT;
        if (ChooseColorW(&cc))
            color = cc.rgbResult;
    }

    void DrawPreview(HWND dlg, int control_id, COLORREF bg, COLORREF fg,
                     const wchar_t* text, const LOGFONTW& font)
    {
        HWND ctrl = GetDlgItem(dlg, control_id);
        if (ctrl == nullptr)
            return;

        RECT rect;
        GetClientRect(ctrl, &rect);
        HDC hdc = GetDC(ctrl);
        HDC mem = CreateCompatibleDC(hdc);
        HBITMAP bitmap = CreateCompatibleBitmap(hdc, rect.right, rect.bottom);
        HGDIOBJ old_bitmap = SelectObject(mem, bitmap);

        HBRUSH brush = CreateSolidBrush(bg);
        FillRect(mem, &rect, brush);
        DeleteObject(brush);

        HFONT hfont = CreateFontIndirectW(&font);
        HGDIOBJ old_font = SelectObject(mem, hfont);
        SetBkMode(mem, TRANSPARENT);
        SetTextColor(mem, fg);
        DrawTextW(mem, text, -1, &rect, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

        SelectObject(mem, old_font);
        DeleteObject(hfont);
        SelectObject(mem, old_bitmap);
        DeleteObject(bitmap);
        DeleteDC(mem);
        ReleaseDC(ctrl, hdc);
    }

    INT_PTR CALLBACK DlgProc(HWND dlg, UINT msg, WPARAM wParam, LPARAM lParam)
    {
        DlgContext* ctx = reinterpret_cast<DlgContext*>(GetWindowLongPtrW(dlg, DWLP_USER));

        switch (msg)
        {
        case WM_INITDIALOG:
        {
            ctx = reinterpret_cast<DlgContext*>(lParam);
            SetWindowLongPtrW(dlg, DWLP_USER, reinterpret_cast<LONG_PTR>(ctx));
            ctx->working = *ctx->data;
            SetChineseTexts(dlg);
            SyncControls(dlg, ctx->working);
            return TRUE;
        }
        case WM_HSCROLL:
        {
            HWND slider = reinterpret_cast<HWND>(lParam);
            if (slider == GetDlgItem(dlg, IDC_SLIDER_DARK_BRIGHTNESS))
            {
                int pos = static_cast<int>(SendDlgItemMessageW(dlg, IDC_SLIDER_DARK_BRIGHTNESS, TBM_GETPOS, 0, 0));
                SetDlgItemInt(dlg, IDC_EDIT_DARK_BRIGHTNESS, pos, FALSE);
            }
            else if (slider == GetDlgItem(dlg, IDC_SLIDER_LIGHT_BRIGHTNESS))
            {
                int pos = static_cast<int>(SendDlgItemMessageW(dlg, IDC_SLIDER_LIGHT_BRIGHTNESS, TBM_GETPOS, 0, 0));
                SetDlgItemInt(dlg, IDC_EDIT_LIGHT_BRIGHTNESS, pos, FALSE);
            }
            return TRUE;
        }
        case WM_COMMAND:
        {
            switch (LOWORD(wParam))
            {
            case IDC_EDIT_DARK_BRIGHTNESS:
            case IDC_EDIT_LIGHT_BRIGHTNESS:
                if (HIWORD(wParam) == EN_CHANGE)
                {
                    int id = (LOWORD(wParam) == IDC_EDIT_DARK_BRIGHTNESS)
                        ? IDC_SLIDER_DARK_BRIGHTNESS : IDC_SLIDER_LIGHT_BRIGHTNESS;
                    BOOL ok = FALSE;
                    UINT v = GetDlgItemInt(dlg,
                        (LOWORD(wParam) == IDC_EDIT_DARK_BRIGHTNESS) ? IDC_EDIT_DARK_BRIGHTNESS : IDC_EDIT_LIGHT_BRIGHTNESS,
                        &ok, FALSE);
                    if (ok)
                        SendDlgItemMessageW(dlg, id, TBM_SETPOS, TRUE, (std::min)(100u, v));
                }
                return TRUE;
            case IDC_EDIT_INDICATOR_TEXT:
                if (HIWORD(wParam) == EN_CHANGE)
                {
                    wchar_t buf[8]{};
                    int len = GetDlgItemTextW(dlg, IDC_EDIT_INDICATOR_TEXT, buf, 8);
                    if (len > 1)
                    {
                        buf[1] = L'\0';
                        SetDlgItemTextW(dlg, IDC_EDIT_INDICATOR_TEXT, buf);
                        SendDlgItemMessageW(dlg, IDC_EDIT_INDICATOR_TEXT, EM_SETSEL, 1, 1);
                    }
                    InvalidateRect(dlg, nullptr, TRUE);
                }
                return TRUE;
            case IDC_BUTTON_DARK_COLOR:
                PickColor(dlg, ctx->working.dark_color);
                SyncControls(dlg, ctx->working);
                return TRUE;
            case IDC_BUTTON_LIGHT_COLOR:
                PickColor(dlg, ctx->working.light_color);
                SyncControls(dlg, ctx->working);
                return TRUE;
            case IDC_BUTTON_FONT:
            {
                CHOOSEFONT cf{};
                LOGFONTW font = ctx->working.font;
                cf.lStructSize = sizeof(cf);
                cf.hwndOwner = dlg;
                cf.lpLogFont = &font;
                cf.Flags = CF_SCREENFONTS | CF_INITTOLOGFONTSTRUCT | CF_NOSCRIPTSEL;
                if (ChooseFontW(&cf))
                {
                    ctx->working.font = font;
                    ctx->working.font_set = true;
                    ctx->working.font_point = (std::max)(1, cf.iPointSize / 10);
                    SyncControls(dlg, ctx->working);
                }
                return TRUE;
            }
            case IDC_BUTTON_RESET:
                ctx->working = SettingData{};
                SyncControls(dlg, ctx->working);
                return TRUE;
            case IDC_BUTTON_APPLY:
                SyncData(dlg, ctx->working);
                if (ctx->on_apply != nullptr && *ctx->on_apply)
                    (*ctx->on_apply)(ctx->working);
                return TRUE;
            case IDOK:
                SyncData(dlg, ctx->working);
                *ctx->data = ctx->working;
                EndDialog(dlg, IDOK);
                return TRUE;
            case IDCANCEL:
                EndDialog(dlg, IDCANCEL);
                return TRUE;
            default:
                break;
            }
            break;
        }
        case WM_DRAWITEM:
        {
            LPDRAWITEMSTRUCT dis = reinterpret_cast<LPDRAWITEMSTRUCT>(lParam);
            if (dis != nullptr && ctx != nullptr)
            {
                if (dis->CtlID == IDC_BUTTON_DARK_COLOR || dis->CtlID == IDC_BUTTON_LIGHT_COLOR)
                {
                    COLORREF bg = (dis->CtlID == IDC_BUTTON_DARK_COLOR)
                        ? ctx->working.dark_color : ctx->working.light_color;
                    RECT rc = dis->rcItem;
                    HBRUSH brush = CreateSolidBrush(bg);
                    FillRect(dis->hDC, &rc, brush);
                    DeleteObject(brush);

                    wchar_t hex[16];
                    ColorHex(bg, hex, 16);
                    int brightness = (GetRValue(bg) + GetGValue(bg) + GetBValue(bg)) / 3;
                    SetBkMode(dis->hDC, TRANSPARENT);
                    SetTextColor(dis->hDC, brightness > 128 ? RGB(0, 0, 0) : RGB(255, 255, 255));
                    DrawTextW(dis->hDC, hex, -1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                }
                else
                {
                    wchar_t text[64]{};
                    GetDlgItemTextW(dlg, IDC_EDIT_INDICATOR_TEXT, text, 64);
                    if (text[0] == L'\0')
                        wcscpy_s(text, L"题");
                    if (dis->CtlID == IDC_PREVIEW_DARK)
                        DrawPreview(dlg, dis->CtlID, RGB(0x1E, 0x1E, 0x1E),
                            ctx->working.dark_color, text, ctx->working.font);
                    else if (dis->CtlID == IDC_PREVIEW_LIGHT)
                        DrawPreview(dlg, dis->CtlID, RGB(0xF3, 0xF3, 0xF3),
                            ctx->working.light_color, text, ctx->working.font);
                }
            }
            return TRUE;
        }
        default:
            break;
        }
        return FALSE;
    }
}

bool OptionsDlg::Show(void* parent_hwnd, SettingData& data,
    const std::function<void(const SettingData&)>& on_apply)
{
    DlgContext ctx;
    ctx.data = &data;
    ctx.on_apply = &on_apply;
    ctx.working = data;

    HMODULE module = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
        GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
        reinterpret_cast<LPCWSTR>(&DlgProc), &module);

    INT_PTR result = DialogBoxParamW(module, MAKEINTRESOURCEW(IDD_OPTIONS_DIALOG),
        reinterpret_cast<HWND>(parent_hwnd), DlgProc, reinterpret_cast<LPARAM>(&ctx));
    return result == IDOK;
}
