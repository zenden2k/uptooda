/*

    Uptooda - free application for uploading images/files to the Internet

    Copyright 2007-2025 Sergey Svistunov (zenden2k@gmail.com)

    Licensed under the Apache License, Version 2.0 (the "License");
    you may not use this file except in compliance with the License.
    You may obtain a copy of the License at

        http://www.apache.org/licenses/LICENSE-2.0

    Unless required by applicable law or agreed to in writing, software
    distributed under the License is distributed on an "AS IS" BASIS,
    WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
    See the License for the specific language governing permissions and
    limitations under the License.

*/

#include "TextParamsWindow.h"

#include <thread>
#include <vector>

#include "Func/WinUtils.h"
#include "Gui/GuiTools.h"
#include "Gui/Helpers/DPIHelper.h"
#include "ImageEditor/Helpers/FontEnumerator.h"
#include "resource.h"

TextParamsWindow::TextParamsWindow() : fontSizeComboboxCustomEdit_(this) {
}

TextParamsWindow::~TextParamsWindow() {
    if (fontEnumerationThread_.joinable()) {
        fontEnumerationThread_.join();
    }
}

void TextParamsWindow::setFont(LOGFONT logFont) {
    font_ = logFont;
    selectCurrentFont();
    CClientDC dc(m_hWnd);
    SetDlgItemInt(IDC_FONTSIZECOMBO, MulDiv(-logFont.lfHeight, 72, GetDeviceCaps(dc, LOGPIXELSY)));
    TBBUTTONINFO bi;
    memset(&bi, 0, sizeof(bi));
    bi.cbSize = sizeof(bi);
    bi.dwMask = TBIF_STATE;
    bi.fsState = TBSTATE_ENABLED | (logFont.lfWeight == FW_BOLD ? TBSTATE_CHECKED : 0);
    textToolbar_.SetButtonInfo(IDC_BOLD, &bi);
    bi.fsState = TBSTATE_ENABLED | (logFont.lfItalic ? TBSTATE_CHECKED : 0);
    textToolbar_.SetButtonInfo(IDC_ITALIC, &bi);
    bi.fsState = TBSTATE_ENABLED | (logFont.lfUnderline ? TBSTATE_CHECKED : 0);
    textToolbar_.SetButtonInfo(IDC_UNDERLINE, &bi);
}

void TextParamsWindow::setTextAlignment(WORD alignment) {
    if (alignment != PFA_LEFT && alignment != PFA_CENTER && alignment != PFA_RIGHT) {
        alignment = PFA_LEFT;
    }
    textAlignment_ = alignment;
    if (textToolbar_) {
        textToolbar_.CheckButton(IDC_ALIGNLEFT, textAlignment_ == PFA_LEFT);
        textToolbar_.CheckButton(IDC_ALIGNCENTER, textAlignment_ == PFA_CENTER);
        textToolbar_.CheckButton(IDC_ALIGNRIGHT, textAlignment_ == PFA_RIGHT);
    }
}

void TextParamsWindow::setTextColor(Gdiplus::Color color) {
    textColor_ = color;
    if (textColorButton_.IsWindow()) {
        textColorButton_.SetColor(color.ToCOLORREF());
    }
    if (toolbarImageList_) {
        const UINT dpi = DPIHelper::GetDpiForDialog(m_hWnd);
        const int iconWidth = DPIHelper::GetSystemMetricsForDpi(SM_CXSMICON, dpi);
        const int iconHeight = DPIHelper::GetSystemMetricsForDpi(SM_CYSMICON, dpi);
        CIcon icon;
        icon.Attach(createTextColorIcon(iconWidth, iconHeight));
        toolbarImageList_.ReplaceIcon(6, icon);
        textToolbar_.Invalidate();
    }
}

LOGFONT TextParamsWindow::getFont() const {
    LOGFONT result = font_;
    const int size = GetDlgItemInt(IDC_FONTSIZECOMBO);
    if (size > 0) {
        CClientDC dc(m_hWnd);
        result.lfHeight = -MulDiv(size, GetDeviceCaps(dc, LOGPIXELSY), 72);
    }
    result.lfWeight = textToolbar_.IsButtonChecked(IDC_BOLD) ? FW_BOLD : FW_NORMAL;
    result.lfItalic = textToolbar_.IsButtonChecked(IDC_ITALIC) != FALSE;
    result.lfUnderline = textToolbar_.IsButtonChecked(IDC_UNDERLINE) != FALSE;
    return result;
}

LRESULT TextParamsWindow::OnInitDialog(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/) {
    SetWindowText(TR("Text Options"));
    fontComboBox_.Attach(GetDlgItem(IDC_FONTCOMBO));
    fontSizeComboBox_.Attach(GetDlgItem(IDC_FONTSIZECOMBO));

    fontSizeComboboxCustomEdit_.SubclassWindow(fontSizeComboBox_.GetWindow(GW_CHILD));
    fontComboBox_.EnableWindow(FALSE);
    fonts_.clear();
    fontEnumerationThread_ = std::thread([window = m_hWnd, &fonts = fonts_] {
        CClientDC dc(nullptr);
        FontEnumerator enumerator(dc, fonts, [window] { ::PostMessage(window, TPWM_FONTSREADY, 0, 0); });
        enumerator.run();
    });
    GuiTools::AddComboBoxItems(m_hWnd, IDC_FONTSIZECOMBO, 19, _T("7"), _T("8"), _T("9"), _T("10"), _T("11"), _T("12"),
                               _T("13"), _T("14"), _T("15"), _T("16"), _T("18"), _T("20"), _T("22"), _T("24"), _T("26"),
                               _T("28"), _T("36"), _T("48"), _T("72"));

    createToolbar();
    textToolbar_.ShowWindow(SW_SHOW);

    RECT colorButtonRect { 0, 0, 1, 1 };
    textColorPickerHost_.Create(textToolbar_.m_hWnd, colorButtonRect, nullptr, WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON);
    textColorPickerFont_ = GuiTools::GetSystemDialogFont();
    textColorPickerHost_.SetFont(textColorPickerFont_);
    textColorButton_.SubclassWindow(textColorPickerHost_.m_hWnd);
    textColorButton_.SetColor(textColor_.ToCOLORREF());
    textColorButton_.SetCustomText(TR("More colors..."));
    textColorButton_.SetColorCodeText(TR("Get color code..."));
    textColorButton_.setOnSelChangeCallback([this](COLORREF color, BOOL valid) {
        if (!valid) {
            return;
        }
        setTextColor(Gdiplus::Color(255, GetRValue(color), GetGValue(color), GetBValue(color)));
        ::SendMessage(GetParent(), TPWM_TEXTCOLORCHANGED, reinterpret_cast<WPARAM>(m_hWnd), color);
    });

    return TRUE;
}

LRESULT TextParamsWindow::OnDestroy(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/) {
    if (fontEnumerationThread_.joinable()) {
        fontEnumerationThread_.join();
    }
    return 0;
}
LRESULT TextParamsWindow::OnClose(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/) {
    ShowWindow(SW_HIDE);
    return 0;
}

LRESULT TextParamsWindow::OnDpiChanged(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/) {
    createToolbar();
    return 0;
}

LRESULT TextParamsWindow::OnFontSelChange(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/) {
    const int selected = fontComboBox_.GetCurSel();
    if (selected == CB_ERR)
        return 0;
    const auto index = fontComboBox_.GetItemData(selected);
    if (index >= fonts_.size())
        return 0;
    const auto& face = fonts_[index];
    _tcscpy_s(font_.lfFaceName, face.lfFaceName);
    font_.lfCharSet = face.lfCharSet;
    font_.lfPitchAndFamily = face.lfPitchAndFamily;
    NotifyParent(CFM_FACE);
    return 0;
}

LRESULT TextParamsWindow::OnFontSizeSelChange(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/,
                                              BOOL& /*bHandled*/) {
    int curSel = fontSizeComboBox_.GetCurSel();
    if (curSel != -1) {
        TCHAR fontSize[100] = _T("");
        fontSizeComboBox_.GetLBText(curSel, fontSize);
        SetDlgItemInt(IDC_FONTSIZECOMBO, StrToInt(fontSize));
    }
    NotifyParent(CFM_SIZE);
    return 0;
}

LRESULT TextParamsWindow::OnBoldClick(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/) {
    NotifyParent(CFM_BOLD);
    return 0;
}

LRESULT TextParamsWindow::OnItalicClick(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/) {
    NotifyParent(CFM_ITALIC);
    return 0;
}

LRESULT TextParamsWindow::OnUnderlineClick(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/) {
    NotifyParent(CFM_UNDERLINE);
    return 0;
}

LRESULT TextParamsWindow::OnAlignmentClick(WORD /*wNotifyCode*/, WORD wID, HWND /*hWndCtl*/, BOOL& /*bHandled*/) {
    switch (wID) {
    case IDC_ALIGNCENTER:
        setTextAlignment(PFA_CENTER);
        break;
    case IDC_ALIGNRIGHT:
        setTextAlignment(PFA_RIGHT);
        break;
    default:
        setTextAlignment(PFA_LEFT);
        break;
    }
    NotifyParentAlignment();
    return 0;
}

LRESULT TextParamsWindow::OnTextColorClick(WORD, WORD, HWND, BOOL&) {
    RECT buttonRect {};
    if (textToolbar_.GetRect(IDC_TEXTCOLORBUTTON, &buttonRect)) {
        textColorPickerHost_.SetWindowPos(nullptr, buttonRect.left, buttonRect.bottom, 0, 0, SWP_NOACTIVATE | SWP_NOZORDER);
    }
    textColorButton_.Click();
    return 0;
}

void TextParamsWindow::selectCurrentFont() {
    fontComboBox_.SetCurSel(fontComboBox_.FindStringExact(-1, font_.lfFaceName));
}

LRESULT TextParamsWindow::onFontsReady(UINT, WPARAM, LPARAM, BOOL&) {
    if (!fontEnumerationThread_.joinable())
        return 0;

    // The worker owns the vector until it finishes. Only the UI thread touches the combo box.
    fontEnumerationThread_.join();
    for (size_t i = 0; i < fonts_.size(); ++i) {
        const int item = fontComboBox_.AddString(fonts_[i].lfFaceName);
        if (item >= 0)
            fontComboBox_.SetItemData(item, i);
    }
    selectCurrentFont();
    fontComboBox_.EnableWindow(fontComboBox_.GetCount() > 0);
    return 0;
}

void TextParamsWindow::createToolbar() {
    RECT toolbarRect;
    GetDlgItem(IDC_TOOLBARPLACEHOLDER).GetWindowRect(&toolbarRect);
    ScreenToClient(&toolbarRect);

    const UINT dpi = DPIHelper::GetDpiForDialog(m_hWnd);
    const int iconWidth = DPIHelper::GetSystemMetricsForDpi(SM_CXSMICON, dpi);
    const int iconHeight = DPIHelper::GetSystemMetricsForDpi(SM_CYSMICON, dpi);
    const DWORD rtlStyle = ServiceLocator::instance()->translator()->isRTL() ? ILC_MIRROR | ILC_PERITEMMIRROR : 0;

    if (toolbarImageList_) {
        textToolbar_.SetImageList(nullptr);
        toolbarImageList_.Destroy();
    }

    toolbarImageList_.Create(iconWidth, iconHeight, ILC_COLOR32 | rtlStyle, 7, 3);

    CIcon iconBold, iconItalic, iconUnderline, iconAlignLeft, iconAlignCenter, iconAlignRight;
    iconBold = GuiTools::LoadSmallIcon(IDI_ICONBOLD, dpi);
    toolbarImageList_.AddIcon(iconBold);
    iconItalic = GuiTools::LoadSmallIcon(IDI_ICONITALIC, dpi);
    toolbarImageList_.AddIcon(iconItalic);
    iconUnderline = GuiTools::LoadSmallIcon(IDI_ICONUNDERLINE, dpi);
    toolbarImageList_.AddIcon(iconUnderline);
    iconAlignLeft = GuiTools::LoadSmallIcon(IDI_ICONALIGNLEFT, dpi);
    toolbarImageList_.AddIcon(iconAlignLeft);
    iconAlignCenter = GuiTools::LoadSmallIcon(IDI_ICONALIGNCENTER, dpi);
    toolbarImageList_.AddIcon(iconAlignCenter);
    iconAlignRight = GuiTools::LoadSmallIcon(IDI_ICONALIGNRIGHT, dpi);
    toolbarImageList_.AddIcon(iconAlignRight);
    CIcon textColorIcon;
    textColorIcon.Attach(createTextColorIcon(iconWidth, iconHeight));
    toolbarImageList_.AddIcon(textColorIcon);

    TBBUTTONINFO bi { };
    bi.cbSize = sizeof(bi);
    bi.dwMask = TBIF_STATE;
    BYTE boldButtonState = TBSTATE_ENABLED;
    BYTE italicButtonState = TBSTATE_ENABLED;
    BYTE underlineButtonState = TBSTATE_ENABLED;

    if (!textToolbar_) {
        textToolbar_.Create(m_hWnd, toolbarRect, _T(""),
                            WS_CHILD | TBSTYLE_LIST | TBSTYLE_FLAT | CCS_NORESIZE | CCS_BOTTOM | CCS_NODIVIDER
                                | TBSTYLE_TOOLTIPS | TBSTYLE_AUTOSIZE);
        textToolbar_.SetExtendedStyle(TBSTYLE_EX_MIXEDBUTTONS);
        textToolbar_.SetButtonStructSize();
    } else {
        TBBUTTONINFO bi = { };
        bi.cbSize = sizeof(bi);
        bi.dwMask = TBIF_STATE;

        textToolbar_.GetButtonInfo(IDC_BOLD, &bi);
        boldButtonState = bi.fsState;

        textToolbar_.GetButtonInfo(IDC_ITALIC, &bi);
        italicButtonState = bi.fsState;

        textToolbar_.GetButtonInfo(IDC_UNDERLINE, &bi);
        underlineButtonState = bi.fsState;
    }

    GuiTools::DeleteAllToolbarButtons(textToolbar_);

    textToolbar_.SetImageList(toolbarImageList_);

    textToolbar_.AddButton(IDC_BOLD, TBSTYLE_CHECK | BTNS_AUTOSIZE, boldButtonState, 0,
                           TR("Bold") + CString(L" (Ctrl+B)"), 0);
    textToolbar_.AddButton(IDC_ITALIC, TBSTYLE_CHECK | BTNS_AUTOSIZE, italicButtonState, 1,
                           TR("Italic") + CString(L" (Ctrl+I)"), 0);
    textToolbar_.AddButton(IDC_UNDERLINE, TBSTYLE_CHECK | BTNS_AUTOSIZE, underlineButtonState, 2,
                           TR("Underline") + CString(L" (Ctrl+U)"), 0);
    TBBUTTON separator { };
    separator.fsStyle = BTNS_SEP;
    textToolbar_.AddButtons(1, &separator);
    textToolbar_.AddButton(IDC_TEXTCOLORBUTTON, BTNS_AUTOSIZE, TBSTATE_ENABLED, 6, TR("Text color"), 0);
    textToolbar_.AddButtons(1, &separator);
    textToolbar_.AddButton(IDC_ALIGNLEFT, TBSTYLE_CHECKGROUP | BTNS_AUTOSIZE,
                           TBSTATE_ENABLED | (textAlignment_ == PFA_LEFT ? TBSTATE_CHECKED : 0), 3, TR("Align left"), 0);
    textToolbar_.AddButton(IDC_ALIGNCENTER, TBSTYLE_CHECKGROUP | BTNS_AUTOSIZE,
                           TBSTATE_ENABLED | (textAlignment_ == PFA_CENTER ? TBSTATE_CHECKED : 0), 4,
                           TR("Align center"), 0);
    textToolbar_.AddButton(IDC_ALIGNRIGHT, TBSTYLE_CHECKGROUP | BTNS_AUTOSIZE,
                           TBSTATE_ENABLED | (textAlignment_ == PFA_RIGHT ? TBSTATE_CHECKED : 0), 5,
                           TR("Align right"), 0);
}

HICON TextParamsWindow::createTextColorIcon(int width, int height) const {
    using namespace Gdiplus;
    Bitmap bitmap(width, height, PixelFormat32bppARGB);
    Graphics graphics(&bitmap);
    graphics.Clear(Color(0, 0, 0, 0));
    graphics.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);

    FontFamily fontFamily(L"Arial");
    Font font(&fontFamily, static_cast<REAL>(height - 4), FontStyleBold, UnitPixel);
    SolidBrush letterBrush(Color(255, 0, 0, 0));
    StringFormat format;
    format.SetAlignment(StringAlignmentCenter);
    format.SetLineAlignment(StringAlignmentNear);
    graphics.DrawString(L"A", 1, &font, RectF(0.0f, -3.0f, static_cast<REAL>(width), static_cast<REAL>(height)),
                        &format, &letterBrush);

    const int lineHeight = (std::max)(2, height / 5);
    SolidBrush colorBrush(textColor_);
    graphics.FillRectangle(&colorBrush, 1, height - lineHeight, (std::max)(1, width - 2), lineHeight);

    HICON icon = nullptr;
    bitmap.GetHICON(&icon);
    return icon;
}

void TextParamsWindow::NotifyParent(DWORD changeMask) {
    ::SendMessage(GetParent(), TPWM_FONTCHANGED, (WPARAM)m_hWnd, (LPARAM)changeMask);
}

void TextParamsWindow::NotifyParentAlignment() {
    ::SendMessage(GetParent(), TPWM_TEXTALIGNCHANGED, reinterpret_cast<WPARAM>(m_hWnd), textAlignment_);
}

CustomEdit::CustomEdit(TextParamsWindow* textParamsWindow) { textParamsWindow_ = textParamsWindow; }

LRESULT CustomEdit::OnKeyUp(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled) {
    if (wParam == VK_RETURN) {
        textParamsWindow_->NotifyParent(CFM_SIZE);
        bHandled = true;
        return 1;
    }
    return 0;
}

LRESULT CustomEdit::OnChar(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled) {
    bHandled = false;
    if (wParam == VK_RETURN) {
        bHandled = true; // stop annoying "ding" sound
        return 1;
    }
    return 0;
}
