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

#include "InputBoxControl.h"

#include <ComDef.h>
#include <Windows.ApplicationModel.Appointments.h>
#include <sstream>
#include <strsafe.h>
#include <wincodec.h>

#include "Core/Images/Utils.h"
#include "Core/i18n/Translator.h"
#include "Func/WinUtils.h"
#include "Gui/Helpers/DPIHelper.h"
#include "ImageEditor/Canvas.h"

#ifndef TO_DEFAULTCOLOREMOJI
#define TO_DEFAULTCOLOREMOJI 0x1000
#endif
#ifndef TO_DISPLAYFONTCOLOR
#define TO_DISPLAYFONTCOLOR 0x2000
#endif

EXTERN_C const GUID DECLSPEC_SELECTANY IID_ITextServices
    = { 0x8d33f740, 0xcf58, 0x11ce, { 0xa8, 0x9d, 0x00, 0xaa, 0x00, 0x6c, 0xad, 0xc5 } };

// EXTERN_C const GUID DECLSPEC_SELECTANY IID_ITextHost = { 0xc5bdd8d0, 0xd26e, 0x11ce, { 0xa8, 0x9e, 0x00, 0xaa, 0x00,
// 0x6c, 0xad, 0xc5 } };

// EXTERN_C const GUID DECLSPEC_SELECTANY IID_ITextHost2 = { 0xc5bdd8d7, 0xd26e, 0x11ce, { 0xa8, 0x9e, 0x00, 0xaa, 0x00,
// 0x6c, 0xad, 0xc5 } };
const GUID IID_ITextHost = {
    0x13E670F4, // Data1
    0x1A5A, // Data2
    0x11CF, // Data3
    { 0xAB, 0xEB, 0x00, 0xAA, 0x00, 0xB6, 0x5E, 0xA1 } // Data4
};

const GUID IID_ITextHost2 = { 0x13E670F5, // Data1
                              0x1A5A, // Data2
                              0x11CF, // Data3
                              { 0xAB, 0xEB, 0x00, 0xAA, 0x00, 0xB6, 0x5E, 0xA1 } };
EXTERN_C const GUID DECLSPEC_SELECTANY IID_ITextServices2
    = { 0x8d33f741, 0xcf58, 0x11ce, { 0xa8, 0x9d, 0x00, 0xaa, 0x00, 0x6c, 0xad, 0xc5 } };

EXTERN_C const GUID IID_IRicheditWindowlessAccessibility
    = { 0x983E572D, 0x20CD, 0x460B, { 0x91, 0x04, 0x83, 0x11, 0x15, 0x92, 0xDD, 0x10 } };

namespace ImageEditor {

static HRESULT(STDAPICALLTYPE* pCreateTextServices)(IUnknown*, ITextHost*, IUnknown**) = nullptr;

CComPtr<ID2D1Bitmap> CreateD2DBitmapFromHBITMAP(ID2D1RenderTarget* target, HBITMAP hBitmap) {
    if (!hBitmap)
        return nullptr;

    BITMAP bmp { };
    GetObject(hBitmap, sizeof(BITMAP), &bmp);

    if (bmp.bmWidth == 0 || bmp.bmHeight == 0) {
        return { };
    }
    D2D1_BITMAP_PROPERTIES props
        = D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED));

    CComPtr<IWICImagingFactory> wicFactory;
    CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wicFactory));

    CComPtr<IWICBitmap> wicBitmap;
    HRESULT hr = wicFactory->CreateBitmapFromHBITMAP(hBitmap, nullptr, WICBitmapUseAlpha, &wicBitmap);
    if (FAILED(hr))
        return nullptr;

    CComPtr<IWICFormatConverter> converter;
    wicFactory->CreateFormatConverter(&converter);
    converter->Initialize(wicBitmap, GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0.0f,
                          WICBitmapPaletteTypeCustom);

    CComPtr<ID2D1Bitmap> d2dBitmap;
    CComPtr<IWICBitmapSource> source;
    converter.QueryInterface(&source);

    CComPtr<IWICBitmapLock> lock;
    UINT width, height;
    source->GetSize(&width, &height);

    target->CreateBitmapFromWicBitmap(source, &props, &d2dBitmap);

    return d2dBitmap;
}

D2D1_RECT_F ScaleRectToLogical(const RECT& physicalRect, FLOAT dpiX, FLOAT dpiY) {
    const FLOAT scaleX = USER_DEFAULT_SCREEN_DPI / dpiX;
    const FLOAT scaleY = USER_DEFAULT_SCREEN_DPI / dpiY;
    return D2D1::RectF(physicalRect.left * scaleX, physicalRect.top * scaleY, physicalRect.right * scaleX,
                       physicalRect.bottom * scaleY);
}

POINT ScalePointToLogical(const POINT& physicalPoint, int dpi) {
    POINT logicalPoint;
    logicalPoint.x = MulDiv(physicalPoint.x, 96, dpi);
    logicalPoint.y = MulDiv(physicalPoint.y, 96, dpi);

    return logicalPoint;
}

inline D2D1_COLOR_F ToD2DColor(const Gdiplus::Color& c) {
    return D2D1::ColorF(c.GetR() / 255.0f, c.GetG() / 255.0f, c.GetB() / 255.0f, c.GetA() / 255.0f);
}

InputBoxControl::InputBoxControl(Canvas* canvas) : canvas_(canvas) {
    d2dMode_ = false;
    ZeroMemory(&charFormat_, sizeof(charFormat_));
    ZeroMemory(&paraFormat_, sizeof(paraFormat_));
    ZeroMemory(&logFont_, sizeof(logFont_));

    cursor_ = ::LoadCursor(nullptr, IDC_IBEAM);
    richEditUIA_ = std::make_unique<WindowlessRichEditUIA>(this);
}

InputBoxControl::~InputBoxControl() {
    if (IsWindow())
        DestroyWindow();
    Destroy();
}

HWND InputBoxControl::Create(HWND hParent, const RECT& rc, DWORD style, DWORD exStyle) {
    d2dMode_ = IsWindows8OrGreater();
    HMODULE h = ::LoadLibrary(_T("msftedit.dll"));
    if (!h) {
        return nullptr;
    }
    pCreateTextServices = reinterpret_cast<decltype(pCreateTextServices)>(::GetProcAddress(h, "CreateTextServices"));
    if (!pCreateTextServices)
        return nullptr;
    canvasOrigin_ = { rc.left, rc.top };
    const POINT origin = canvas_ ? canvas_->imageToClient(canvasOrigin_) : canvasOrigin_;
    RECT rcCopy = { origin.x, origin.y, origin.x + rc.right - rc.left, origin.y + rc.bottom - rc.top };
    CWindowImpl::Create(hParent, rcCopy, L"", style, exStyle);
    ::GetClientRect(m_hWnd, &clientRect_);
    if (!CreateTextServices()) {
        DestroyWindow();
        return nullptr;
    }
    richEditUIA_->Initialize(services_, hostWindow_, clientRect_);
    return m_hWnd;
}

void InputBoxControl::Destroy() {
    if (services_) {
        if (uiActive_) {
            services_->OnTxUIDeactivate();
            uiActive_ = false;
        }
        if (inPlaceActive_) {
            services_->OnTxInPlaceDeactivate();
            inPlaceActive_ = false;
        }
    }
    services_.Release();
    services2_.Release();
    servicesUnk_.Release();
    // UiaReturnRawElementProvider(hostWindow_, 0, 0, NULL);
    /*if (m_hWnd)
        DestroyWindow();*/
}

bool InputBoxControl::CreateTextServices() {
    if (!pCreateTextServices)
        return false;
    CComPtr<IUnknown> punk;
    HRESULT hr = pCreateTextServices(nullptr, static_cast<ITextHost*>(this), &punk);
    if (FAILED(hr))
        return false;

    servicesUnk_ = punk;
    hr = punk->QueryInterface(IID_ITextServices, (void**)&services_);
    if (FAILED(hr))
        return false;

    hr = punk->QueryInterface(IID_ITextServices2, (void**)&services2_);

    ApplyDefaults();
    lastPlainText_ = getPlainText();
    return true;
}

void InputBoxControl::ApplyDefaults() {
    if (!services_)
        return;

    LRESULT editStyle = 0;

    // services_->TxSendMessage(EM_SETEDITSTYLE, SES_SCROLLONKILLFOCUS, SES_SCROLLONKILLFOCUS, nullptr);

    if (d2dMode_) {
        services_->TxSendMessage(EM_SETEDITSTYLE, 0, SES_LOGICALCARET, nullptr);
    }
    services_->TxSendMessage(EM_GETEDITSTYLE, 0, 0, &editStyle);

    // Transparent background, font/paragraph, and event mask.
    services_->TxSendMessage(EM_SETBKGNDCOLOR, 0, CLR_NONE, nullptr);
    services_->TxSendMessage(EM_SETCHARFORMAT, SCF_ALL, (LPARAM)&charFormat_, nullptr);
    services_->TxSendMessage(EM_SETPARAFORMAT, 0, (LPARAM)&paraFormat_, nullptr);

    DWORD mask = ENM_CHANGE | ENM_REQUESTRESIZE | ENM_SELCHANGE;
    services_->TxSendMessage(EM_SETEVENTMASK, 0, mask, nullptr);

    // Enable multiline input and automatic scrolling without hiding the selection.
    LONG style = ES_MULTILINE | ES_NOHIDESEL | ES_WANTRETURN;
    if (autoVerticalScroll_) {
        style |= ES_AUTOVSCROLL;
    }
    services_->TxSendMessage(EM_SETOPTIONS, ECOOP_OR, style, nullptr);

    // Enable emoji support and improved rendering.
    // services_->TxSendMessage(EM_SETTEXTMODE, TM_RICHTEXT, 0, nullptr); // Use RTF instead of plain text.

    // Keep font binding for missing glyphs (e.g. emoji), but use document font rules.
    // IMF_UIFONTS makes binding prefer UI defaults over the font selected for new text.
    LRESULT langOptions = 0;
    services_->TxSendMessage(EM_GETLANGOPTIONS, 0, 0, &langOptions);
    langOptions |= IMF_AUTOFONT;
    langOptions &= ~(IMF_UIFONTS | IMF_DUALFONT);
    services_->TxSendMessage(EM_SETLANGOPTIONS, 0, langOptions, nullptr);

    BIDIOPTIONS bidiOptions { };
    bidiOptions.cbSize = sizeof(bidiOptions);
    bidiOptions.wMask = BOM_UNICODEBIDI;
    bidiOptions.wEffects = BOE_UNICODEBIDI;
    services_->TxSendMessage(EM_SETBIDIOPTIONS, 0, (LPARAM)&bidiOptions, nullptr);

    // Remove this if RTF input should be enabled by default.
    // services_->TxSendMessage(EM_SETTEXTMODE, TM_PLAINTEXT, 0, nullptr);
    services_->TxSendMessage(EM_SETZOOM, 0, 0, nullptr);

    services_->TxSendMessage(EM_SETTYPOGRAPHYOPTIONS,
                             TO_ADVANCEDTYPOGRAPHY | TO_DEFAULTCOLOREMOJI | TO_DISPLAYFONTCOLOR,
                             TO_ADVANCEDTYPOGRAPHY | TO_DEFAULTCOLOREMOJI | TO_DISPLAYFONTCOLOR, nullptr);
}

void InputBoxControl::requestContentResize() {
    if (!services_) {
        return;
    }

    acceptRequestedResize_ = true;
    services_->TxSendMessage(EM_REQUESTRESIZE, 0, 0, nullptr);
    acceptRequestedResize_ = false;
}

std::wstring InputBoxControl::getPlainText() {
    if (!services_) {
        return { };
    }

    LRESULT length = 0;
    services_->TxSendMessage(WM_GETTEXTLENGTH, 0, 0, &length);
    std::wstring text(static_cast<size_t>(length) + 1, L'\0');
    LRESULT copied = 0;
    services_->TxSendMessage(WM_GETTEXT, text.size(), reinterpret_cast<LPARAM>(text.data()), &copied);
    text.resize(static_cast<size_t>(copied));
    return text;
}

// InputBox
void InputBoxControl::show(bool show) {
    if (visible_ == show)
        return;
    visible_ = show;
    if (!show) {
        if (services_) {
            services_->TxSendMessage(EM_SETSEL, 0, 0, nullptr);
        }
    }
    // The HWND only hosts text services and timers; pixels are drawn by TextElement.
    ShowWindow(SW_HIDE);
    if (services_) {
        if (show) {
            if (!inPlaceActive_) {
                services_->OnTxInPlaceActivate(nullptr);
                inPlaceActive_ = true;
            }
            if (::GetFocus() != m_hWnd) {
                ::SetFocus(m_hWnd);
            }
            if (::GetFocus() != m_hWnd) {
                // Keep ordinary input working even if Windows refuses to focus the hidden host window.
                if (!uiActive_) {
                    services_->OnTxUIActivate();
                    uiActive_ = true;
                }
                services_->TxSendMessage(WM_SETFOCUS, 0, 0, nullptr);
                TxShowCaret(TRUE);
            }
        } else {
            if (::GetFocus() == m_hWnd) {
                ::SetFocus(GetParent());
            } else if (uiActive_) {
                TxShowCaret(FALSE);
                services_->TxSendMessage(WM_KILLFOCUS, 0, 0, nullptr);
                services_->OnTxUIDeactivate();
                uiActive_ = false;
            }
            if (inPlaceActive_) {
                services_->OnTxInPlaceDeactivate();
                inPlaceActive_ = false;
            }
        }
    }
    invalidate();
}

void InputBoxControl::resize(int x, int y, int w, int h, std::vector<MovableElement::Grip> grips) {
    grips_ = std::move(grips);
    canvasOrigin_ = { x, y };
    const POINT origin = canvas_ ? canvas_->imageToClient(canvasOrigin_) : canvasOrigin_;

    UINT flags = SWP_NOZORDER | SWP_NOACTIVATE;
    if (w < 0 || h < 0) {
        flags |= SWP_NOSIZE;
    }
    ::SetWindowPos(m_hWnd, 0, origin.x, origin.y, w, h, flags);
    ::GetClientRect(m_hWnd, &clientRect_);
}

bool InputBoxControl::CreateD2DBitmapFromGdiplus(Gdiplus::Bitmap* gdipBitmap, Gdiplus::Rect sourceRect,
                                                 ID2D1Bitmap** d2dBitmap) {
    if (!renderTarget_ || !gdipBitmap || sourceRect.IsEmptyArea()) {
        return false;
    }

    // Retrieve the pixel data.
    Gdiplus::BitmapData bitmapData;
    // Gdiplus::Rect lockRect(0, 0, sourceRect.Width, sourceRect.Height);
    if (gdipBitmap->LockBits(&sourceRect, Gdiplus::ImageLockModeRead, PixelFormat32bppPARGB, &bitmapData)
        == Gdiplus::Ok) {
        FLOAT dpiX = 96.0f, dpiY = 96.0f;
        // renderTarget_->GetDpi(&dpiX, &dpiY);

        // Create the D2D bitmap.
        D2D1_BITMAP_PROPERTIES bitmapProps = D2D1::BitmapProperties(
            D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), dpiX, dpiY);

        HRESULT hr = renderTarget_->CreateBitmap(D2D1::SizeU(sourceRect.Width, sourceRect.Height), bitmapData.Scan0,
                                                 bitmapData.Stride, bitmapProps, d2dBitmap);

        gdipBitmap->UnlockBits(&bitmapData);
        return SUCCEEDED(hr);
    }

    return false;
}

void InputBoxControl::render(Gdiplus::Graphics* graphics, Gdiplus::Bitmap* background, Gdiplus::Color bgColor,
                             Gdiplus::Rect layoutArea) {
    Gdiplus::Rect rc = canvas_->currentRenderingRect();
    Gdiplus::Rect rcRelative = rc;
    rcRelative.Intersect(layoutArea);
    if (rcRelative.Width <= 0 || rcRelative.Height <= 0) {
        return;
    }

    if (!d2dMode_ || !InitializeD2D()) {
        HDC mainHdc = graphics->GetHDC();

        // Create a memory DC and bitmap.
        CDC memHdc;
        memHdc.CreateCompatibleDC(mainHdc);

        // Create a DIB section for direct access to its pixels.
        BITMAPINFO bmi = { };
        bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bmi.bmiHeader.biWidth = layoutArea.Width;
        bmi.bmiHeader.biHeight = -layoutArea.Height; // Use a top-down bitmap.
        bmi.bmiHeader.biPlanes = 1;
        bmi.bmiHeader.biBitCount = 32;
        bmi.bmiHeader.biCompression = BI_RGB;

        void* bits = nullptr;
        CBitmap textBitmap;
        textBitmap.CreateDIBSection(memHdc, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
        HBITMAP oldBitmap = memHdc.SelectBitmap(textBitmap);

        // Copy the background into the temporary bitmap.
        if (background) {
            Gdiplus::Graphics bgGraphics(memHdc);
            bgGraphics.DrawImage(background, Gdiplus::Rect(0, 0, layoutArea.Width, layoutArea.Height), 0, 0,
                                 layoutArea.Width, layoutArea.Height, Gdiplus::UnitPixel);
        } else {
            RECT fillRect = { 0, 0, layoutArea.Width, layoutArea.Height };
            CBrush brush;
            brush.CreateSolidBrush(bgColor.ToCOLORREF());
            memHdc.FillRect(&fillRect, brush);
        }

        // Render the text over the prepared background.
        memHdc.SetBkMode(TRANSPARENT);

        RECTL rc = { 0, 0, static_cast<LONG>(layoutArea.Width), static_cast<LONG>(layoutArea.Height) };
        services_->TxDraw(DVASPECT_CONTENT, 0, nullptr, nullptr, memHdc, nullptr, &rc, nullptr, nullptr, nullptr, 0, 0);
        if (visible_ && caretVisible_ && caretCreated_ && caretBlinkOn_) {
            const int caretWidth = std::max(1, caretWidth_);

            if (isCaretItalic()) {
                const int slant = std::max(1, caretHeight_ / 4);
                POINT points[] = { { caretPos_.x + slant, caretPos_.y },
                                   { caretPos_.x + slant + caretWidth, caretPos_.y },
                                   { caretPos_.x + caretWidth, caretPos_.y + caretHeight_ },
                                   { caretPos_.x, caretPos_.y + caretHeight_ } };
                CRgn caretRegion;
                caretRegion.CreatePolygonRgn(points, 4, WINDING);
                if (caretRegion) {
                    memHdc.FillRgn(caretRegion, static_cast<HBRUSH>(::GetStockObject(BLACK_BRUSH)));
                }
            } else {
                RECT caretRect = { caretPos_.x, caretPos_.y, caretPos_.x + caretWidth, caretPos_.y + caretHeight_ };
                memHdc.FillRect(&caretRect, static_cast<HBRUSH>(::GetStockObject(BLACK_BRUSH)));
            }
        }
        graphics->ReleaseHDC(mainHdc);
        // Composite the temporary bitmap through GDI+ so the canvas clip is preserved.
        Gdiplus::Bitmap gdipBitmap(textBitmap, nullptr);
        graphics->DrawImage(&gdipBitmap, layoutArea.X, layoutArea.Y);

        memHdc.SelectBitmap(oldBitmap);
        return;
    }

    if (!services2_) {
        return;
    }

    HDC mainHdc = graphics->GetHDC();
    if (!mainHdc) {
        return;
    }

    CDC memHdc;
    memHdc.CreateCompatibleDC(mainHdc);

    BITMAPINFO bitmapInfo { };
    bitmapInfo.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bitmapInfo.bmiHeader.biWidth = layoutArea.Width;
    bitmapInfo.bmiHeader.biHeight = -layoutArea.Height;
    bitmapInfo.bmiHeader.biPlanes = 1;
    bitmapInfo.bmiHeader.biBitCount = 32;
    bitmapInfo.bmiHeader.biCompression = BI_RGB;

    void* bits = nullptr;
    CBitmap textBitmap;
    textBitmap.CreateDIBSection(memHdc, &bitmapInfo, DIB_RGB_COLORS, &bits, nullptr, 0);
    HBITMAP oldBitmap = memHdc.SelectBitmap(textBitmap);
    graphics->ReleaseHDC(mainHdc);

    // Render into an isolated bitmap. Binding Direct2D to the canvas bitmap directly may discard pixels
    // outside the current update rectangle, so text belonging to later elements disappears depending on
    // their z-order.
    RECT bindRect = { 0, 0, layoutArea.Width, layoutArea.Height };
    HRESULT hr = renderTarget_->BindDC(memHdc, &bindRect);
    if (FAILED(hr)) {
        memHdc.SelectBitmap(oldBitmap);
        return;
    }

    renderTarget_->BeginDraw();
    FLOAT dpiX = 96.0f, dpiY = 96.0f;
    renderTarget_->GetDpi(&dpiX, &dpiY);

    CRect layoutRect { 0, 0, layoutArea.Width, layoutArea.Height };
    const D2D1_RECT_F bgRect = ScaleRectToLogical(layoutRect, dpiX, dpiY);
    if (background) {
        CComPtr<ID2D1Bitmap> d2dBackground;
        const Gdiplus::Rect sourceRect(0, 0, layoutArea.Width, layoutArea.Height);
        if (CreateD2DBitmapFromGdiplus(background, sourceRect, &d2dBackground)) {
            renderTarget_->DrawBitmap(d2dBackground, bgRect);
        }
    } else {
        CComPtr<ID2D1SolidColorBrush> backgroundBrush;
        renderTarget_->CreateSolidColorBrush(ToD2DColor(bgColor), &backgroundBrush);
        renderTarget_->FillRectangle(bgRect, backgroundBrush);
    }

    RECTL textRect = { 0, 0, layoutArea.Width, layoutArea.Height };
    services2_->TxDrawD2D(renderTarget_, &textRect, &layoutRect, 0);

    if (visible_ && caretVisible_ && caretCreated_ && caretBlinkOn_) {
        int caretX = MulDiv(caretPos_.x, USER_DEFAULT_SCREEN_DPI, dpiX);
        int caretY = MulDiv(caretPos_.y, USER_DEFAULT_SCREEN_DPI, dpiY);
        int caretWidth = MulDiv(caretWidth_, USER_DEFAULT_SCREEN_DPI, dpiX);
        int caretHeight = MulDiv(caretHeight_, USER_DEFAULT_SCREEN_DPI, dpiY);

        CComPtr<ID2D1SolidColorBrush> caretBrush;
        if (SUCCEEDED(renderTarget_->CreateSolidColorBrush(D2D1::ColorF(D2D1::ColorF::Black), &caretBrush))) {
            if (isCaretItalic()) {
                const FLOAT slant = static_cast<FLOAT>(std::max(1, caretHeight / 4));
                renderTarget_->DrawLine(
                    D2D1::Point2F(static_cast<FLOAT>(caretX) + slant, static_cast<FLOAT>(caretY)),
                    D2D1::Point2F(static_cast<FLOAT>(caretX), static_cast<FLOAT>(caretY + caretHeight)), caretBrush,
                    static_cast<FLOAT>(std::max(1, caretWidth)));
            } else {
                const D2D1_RECT_F caretRect = D2D1::RectF(static_cast<FLOAT>(caretX), static_cast<FLOAT>(caretY),
                                                          static_cast<FLOAT>(caretX + std::max(1, caretWidth)),
                                                          static_cast<FLOAT>(caretY + caretHeight));
                renderTarget_->FillRectangle(caretRect, caretBrush);
            }
        }
    }

    hr = renderTarget_->EndDraw();
    if (hr == D2DERR_RECREATE_TARGET) {
        renderTarget_.Release();
    }

    if (SUCCEEDED(hr)) {
        Gdiplus::Bitmap renderedText(textBitmap, nullptr);
        graphics->DrawImage(&renderedText, layoutArea.X, layoutArea.Y);
    }
    memHdc.SelectBitmap(oldBitmap);
}

bool InputBoxControl::isCaretItalic() {
    CHARFORMAT2 format { };
    format.cbSize = sizeof(format);
    if (services_
        && SUCCEEDED(
            services_->TxSendMessage(EM_GETCHARFORMAT, SCF_SELECTION, reinterpret_cast<LPARAM>(&format), nullptr))) {
        return (format.dwMask & CFM_ITALIC) && (format.dwEffects & CFE_ITALIC);
    }
    return (charFormat_.dwEffects & CFE_ITALIC) != 0;
}

LOGFONT InputBoxControl::getSelectionFont() {
    LOGFONT result = logFont_;
    if (!services_)
        return result;

    CHARFORMAT2 format { };
    format.cbSize = sizeof(format);
    services_->TxSendMessage(EM_GETCHARFORMAT, SCF_SELECTION, (LPARAM)&format, nullptr);

    if (format.dwMask & CFM_FACE) {
        wcsncpy_s(result.lfFaceName, format.szFaceName, _TRUNCATE);
    }
    if (format.dwMask & CFM_SIZE) {
        int dpi = DPIHelper::GetDpiForWindow(m_hWnd);
        result.lfHeight = -MulDiv(format.yHeight, dpi, 72 * 20);
    }
    if (format.dwMask & CFM_WEIGHT) {
        result.lfWeight = format.wWeight;
    }
    if (format.dwMask & CFM_BOLD) {
        result.lfWeight = (format.dwEffects & CFE_BOLD) ? FW_BOLD : FW_NORMAL;
    }
    if (format.dwMask & CFM_ITALIC) {
        result.lfItalic = (format.dwEffects & CFE_ITALIC) != 0;
    }
    if (format.dwMask & CFM_UNDERLINE) {
        result.lfUnderline = (format.dwEffects & CFE_UNDERLINE) != 0;
    }
    if (format.dwMask & CFM_STRIKEOUT) {
        result.lfStrikeOut = (format.dwEffects & CFE_STRIKEOUT) != 0;
    }
    if (format.dwMask & CFM_CHARSET) {
        result.lfCharSet = format.bCharSet;
    }

    return result;
}

Gdiplus::Color InputBoxControl::getSelectionTextColor() {
    COLORREF color = textColor_;
    if (services_) {
        CHARFORMAT2 format { };
        format.cbSize = sizeof(format);
        if (SUCCEEDED(
                services_->TxSendMessage(EM_GETCHARFORMAT, SCF_SELECTION, reinterpret_cast<LPARAM>(&format), nullptr))
            && (format.dwMask & CFM_COLOR)) {
            color = format.crTextColor;
        }
    }
    return Gdiplus::Color(255, GetRValue(color), GetGValue(color), GetBValue(color));
}

bool InputBoxControl::isVisible() { return visible_; }

void InputBoxControl::invalidate() {
    if (canvas_ && visible_ && clientRect_.right > 0 && clientRect_.bottom > 0) {
        RECT rect = { canvasOrigin_.x, canvasOrigin_.y, canvasOrigin_.x + clientRect_.right,
                      canvasOrigin_.y + clientRect_.bottom };
        canvas_->updateView(rect);
    }
}

void InputBoxControl::setWordWrap(bool enabled) {
    if (wordWrap_ == enabled) {
        return;
    }
    wordWrap_ = enabled;
    if (services_) {
        services_->OnTxPropertyBitsChange(TXTBIT_WORDWRAP, wordWrap_ ? TXTBIT_WORDWRAP : 0);
        requestContentResize();
    }
}

void InputBoxControl::setAutoVerticalScroll(bool enabled) {
    if (autoVerticalScroll_ == enabled) {
        return;
    }
    autoVerticalScroll_ = enabled;
    if (services_) {
        LRESULT options = 0;
        services_->TxSendMessage(EM_GETOPTIONS, 0, 0, &options);
        if (autoVerticalScroll_) {
            options |= ES_AUTOVSCROLL;
        } else {
            options &= ~ES_AUTOVSCROLL;
        }
        services_->TxSendMessage(EM_SETOPTIONS, ECOOP_SET, options, nullptr);
        if (!autoVerticalScroll_) {
            POINT scrollPosition { };
            services_->TxSendMessage(EM_SETSCROLLPOS, 0, reinterpret_cast<LPARAM>(&scrollPosition), nullptr);
        }
    }
}

LRESULT InputBoxControl::handleMessage(UINT message, WPARAM wParam, LPARAM lParam) {
    BOOL handled = TRUE;
    if (message >= WM_MOUSEFIRST && message <= WM_MOUSELAST)
        return OnMouse(message, wParam, lParam, handled);
    if (message >= WM_KEYFIRST && message <= WM_KEYLAST)
        return OnKey(message, wParam, lParam, handled);
    if ((message >= WM_IME_STARTCOMPOSITION && message <= WM_IME_ENDCOMPOSITION) || message == WM_IME_CHAR
        || message == WM_IME_NOTIFY || message == WM_IME_REQUEST)
        return OnIme(message, wParam, lParam, handled);
    if (message == WM_CONTEXTMENU)
        return OnContextMenu(message, wParam, lParam, handled);
    return 0;
}

void InputBoxControl::setTextColor(Gdiplus::Color color) {
    textColor_ = color.ToCOLORREF();
    charFormat_.crTextColor = textColor_;
    charFormat_.dwMask |= CFM_COLOR;

    if (services_) {
        if (visible_ && ::GetFocus() != m_hWnd)
            ::SetFocus(m_hWnd);

        CHARFORMAT2 format { };
        format.cbSize = sizeof(format);
        format.dwMask = CFM_COLOR;
        format.crTextColor = textColor_;
        WPARAM flags = visible_ ? SCF_SELECTION : SCF_ALL;
        LRESULT result = 0;
        HRESULT hr = services_->TxSendMessage(EM_SETCHARFORMAT, flags, reinterpret_cast<LPARAM>(&format), &result);
        if (FAILED(hr) || !result)
            LOG(WARNING) << "Failed to set RichEdit text color, hr=" << hr;
    }
}

void InputBoxControl::setFont(LOGFONT font, DWORD changeMask) {
    constexpr DWORD DEFAULT_MASK = CFM_FACE | CFM_BOLD | CFM_ITALIC | CFM_UNDERLINE | CFM_STRIKEOUT;
    logFont_ = font;

    CHARFORMAT2 format { };
    format.cbSize = sizeof(format);
    format.dwMask = changeMask ? changeMask : DEFAULT_MASK;
    if (format.dwMask & CFM_FACE)
        format.dwMask |= CFM_CHARSET;
    // format.dwMask&= ~CFM_CHARSET;
    if ((format.dwMask & CFM_SIZE) && logFont_.lfHeight != 0) {
        int dpi = DPIHelper::GetDpiForWindow(m_hWnd);
        int pointSize = MulDiv(-logFont_.lfHeight, 72, dpi);
        format.yHeight = pointSize * 20;
        charFormat_.yHeight = format.yHeight;
    }

    if (format.dwMask & CFM_FACE) {
        wcsncpy_s(format.szFaceName, logFont_.lfFaceName, _TRUNCATE);
        wcsncpy_s(charFormat_.szFaceName, logFont_.lfFaceName, _TRUNCATE);
    }
    if (format.dwMask & CFM_CHARSET) {
        format.bCharSet = logFont_.lfCharSet;
        charFormat_.bCharSet = logFont_.lfCharSet;
    }
    if (format.dwMask & CFM_WEIGHT) {
        format.wWeight = static_cast<WORD>(logFont_.lfWeight);
        charFormat_.wWeight = format.wWeight;
    }
    if (format.dwMask & CFM_OFFSET) {
        format.yOffset = 0;
        charFormat_.yOffset = 0;
    }

    auto setEffect = [this, &format](DWORD mask, DWORD effect, bool enabled) {
        if (!(format.dwMask & mask))
            return;
        if (enabled) {
            format.dwEffects |= effect;
            charFormat_.dwEffects |= effect;
        } else {
            charFormat_.dwEffects &= ~effect;
        }
    };
    setEffect(CFM_BOLD, CFE_BOLD, logFont_.lfWeight >= FW_BOLD);
    setEffect(CFM_ITALIC, CFE_ITALIC, logFont_.lfItalic != FALSE);
    setEffect(CFM_UNDERLINE, CFE_UNDERLINE, logFont_.lfUnderline != FALSE);
    setEffect(CFM_STRIKEOUT, CFE_STRIKEOUT, logFont_.lfStrikeOut != FALSE);

    charFormat_.cbSize = sizeof(charFormat_);
    charFormat_.dwMask |= format.dwMask;

    if (services_) {
        if (visible_ && ::GetFocus() != m_hWnd)
            ::SetFocus(m_hWnd);

        WPARAM flags = visible_ ? SCF_SELECTION : SCF_ALL;
        LRESULT result = 0;
        HRESULT hr = services_->TxSendMessage(EM_SETCHARFORMAT, flags, (LPARAM)&format, &result);
        if (FAILED(hr) || !result)
            LOG(WARNING) << "Failed to set RichEdit font, hr=" << hr << ", mask=" << std::hex << format.dwMask;
        requestContentResize();
    }
}

void InputBoxControl::setTextAlignment(WORD alignment) {
    if (alignment != PFA_LEFT && alignment != PFA_CENTER && alignment != PFA_RIGHT) {
        return;
    }

    paraFormat_.dwMask |= PFM_ALIGNMENT;
    paraFormat_.wAlignment = alignment;
    if (services_) {
        PARAFORMAT2 format { };
        format.cbSize = sizeof(format);
        format.dwMask = PFM_ALIGNMENT;
        format.wAlignment = alignment;
        services_->TxSendMessage(EM_SETPARAFORMAT, 0, reinterpret_cast<LPARAM>(&format), nullptr);
        invalidate();
    }
}

WORD InputBoxControl::getTextAlignment() {
    PARAFORMAT2 format { };
    format.cbSize = sizeof(format);
    format.dwMask = PFM_ALIGNMENT;
    if (services_) {
        services_->TxSendMessage(EM_GETPARAFORMAT, 0, reinterpret_cast<LPARAM>(&format), nullptr);
        if (format.dwMask & PFM_ALIGNMENT) {
            return format.wAlignment;
        }
    }
    return paraFormat_.wAlignment;
}

void InputBoxControl::setRawText(const std::string& text) {
    if (!services_)
        return;
    std::stringstream ss(text);
    EDITSTREAM es { };
    es.dwCookie = (DWORD_PTR)&ss;
    es.pfnCallback = &InputBoxControl::EditStreamInCallback;
    services_->TxSendMessage(EM_STREAMIN, SF_RTF, (LPARAM)&es, nullptr);
    const std::wstring currentText = getPlainText();
    if (currentText != lastPlainText_) {
        lastPlainText_ = currentText;
        requestContentResize();
    }
    onTextChanged(L"");
}

std::string InputBoxControl::getRawText() {
    if (!services_)
        return { };
    std::stringstream ss;
    EDITSTREAM es { };
    es.dwCookie = (DWORD_PTR)&ss;
    es.pfnCallback = &InputBoxControl::EditStreamOutCallback;
    services_->TxSendMessage(EM_STREAMOUT, SF_RTF, (LPARAM)&es, nullptr);
    return ss.str();
}

bool InputBoxControl::isEmpty() {
    if (!services_)
        return true;
    LRESULT len { };
    services_->TxSendMessage(WM_GETTEXTLENGTH, 0, 0, &len);
    return len == 0;
}

// Stream callbacks
DWORD CALLBACK InputBoxControl::EditStreamOutCallback(DWORD_PTR dwCookie, LPBYTE pbBuff, LONG cb, LONG* pcb) {
    auto* ss = reinterpret_cast<std::stringstream*>(dwCookie);
    ss->write((const char*)pbBuff, cb);
    *pcb = cb;
    return 0;
}

DWORD CALLBACK InputBoxControl::EditStreamInCallback(DWORD_PTR dwCookie, LPBYTE pbBuff, LONG cb, LONG* pcb) {
    auto* ss = reinterpret_cast<std::stringstream*>(dwCookie);
    ss->read((char*)pbBuff, cb);
    *pcb = static_cast<LONG>(ss->gcount());
    return 0;
}

// WTL handlers
LRESULT InputBoxControl::OnCreate(UINT, WPARAM, LPARAM, BOOL& bHandled) {
    hostWindow_ = m_hWnd;
    int dpi = DPIHelper::GetDpiForWindow(m_hWnd);
    // Default font: Segoe UI 11 pt.
    wcscpy_s(logFont_.lfFaceName, L"Segoe UI Emoji");
    logFont_.lfHeight = -MulDiv(11, dpi, 72);
    logFont_.lfWeight = FW_NORMAL;

    charFormat_.cbSize = sizeof(charFormat_);
    charFormat_.dwMask = CFM_FACE | CFM_SIZE | CFM_COLOR /* | CFM_WEIGHT*/;
    charFormat_.yHeight = 11 * 20;
    charFormat_.crTextColor = textColor_;
    charFormat_.bCharSet = DEFAULT_CHARSET;
    // charFormat_.dwMask |= CFM_BOLD;
    // charFormat_.dwEffects |= CFE_BOLD;  // Enable bold.
    // charFormat_.dwEffects &= ~CFE_BOLD; // Disable bold.
    wcsncpy_s(charFormat_.szFaceName, logFont_.lfFaceName, _TRUNCATE);

    paraFormat_.cbSize = sizeof(paraFormat_);
    paraFormat_.dwMask = PFM_ALIGNMENT;
    paraFormat_.wAlignment = PFA_LEFT;

    bHandled = FALSE; // Let the base handler process the message.
    return 0;
}
LRESULT InputBoxControl::OnDestroy(UINT, WPARAM, LPARAM, BOOL&) {
    Destroy();
    return 0;
}
LRESULT InputBoxControl::OnSize(UINT, WPARAM, LPARAM lParam, BOOL&) {
    int w = LOWORD(lParam), h = HIWORD(lParam);
    ::GetClientRect(m_hWnd, &clientRect_);
    if (services_) {
        isResizing_ = true;
        services_->OnTxPropertyBitsChange(TXTBIT_CLIENTRECTCHANGE, TXTBIT_CLIENTRECTCHANGE);
        isResizing_ = false;
        // onSizeChanged(w, h);
    }
    return 0;
}

LRESULT InputBoxControl::OnPaint(UINT, WPARAM, LPARAM, BOOL&) { return 0; }

LRESULT InputBoxControl::OnSetFocus(UINT, WPARAM, LPARAM, BOOL&) {
    if (services_) {
        if (!inPlaceActive_) {
            services_->OnTxInPlaceActivate(nullptr);
            inPlaceActive_ = true;
        }
        if (!uiActive_) {
            services_->OnTxUIActivate();
            uiActive_ = true;
        }
        // Windowless RichEdit requires a null opposite-window handle for focus messages.
        services_->TxSendMessage(WM_SETFOCUS, 0, 0, nullptr);
    }
    TxShowCaret(TRUE);

    return 0;
}
LRESULT InputBoxControl::OnKillFocus(UINT, WPARAM, LPARAM, BOOL&) {
    TxShowCaret(FALSE);
    // charFormat_.dwMask = 0;

    LRESULT result = 0;
    if (services_) {
        services_->TxSendMessage(WM_KILLFOCUS, 0, 0, &result);
        if (uiActive_) {
            services_->OnTxUIDeactivate();
            uiActive_ = false;
        }
    }

    return result;
}

LRESULT InputBoxControl::OnTimer(UINT, WPARAM id, LPARAM lParam, BOOL&) {
    if (id == CARET_TIMER_ID) {
        caretBlinkOn_ = !caretBlinkOn_;
        if (caretVisible_) {
            invalidate();
        }
        return 0;
    }
    LRESULT result = 0;
    if (services_)
        services_->TxSendMessage(WM_TIMER, id, lParam, &result);
    return result;
}

LRESULT InputBoxControl::OnMouse(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled) {
    bHandled = false;
    LRESULT result = 0;
    if (services_)
        services_->TxSendMessage(uMsg, wParam, lParam, &result);
    return result;
}

LRESULT InputBoxControl::OnKey(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled) {
    const bool controlPressed = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
    const bool altPressed = (GetKeyState(VK_MENU) & 0x8000) != 0;
    if (services_ && controlPressed && !altPressed) {
        // TranslateMessage also generates control characters for these shortcuts.
        if (uMsg == WM_CHAR && (wParam == 0x02 || wParam == 0x09 || wParam == 0x15 || wParam == 0x1a)) {
            bHandled = TRUE;
            return 0;
        }
        if (uMsg == WM_KEYDOWN) {
            if (wParam == 'Z') {
                bHandled = TRUE;
                LRESULT result = 0;
                services_->TxSendMessage(EM_UNDO, 0, 0, &result);
                requestContentResize();
                invalidate();
                return result;
            }

            DWORD formatMask = 0;
            DWORD formatEffect = 0;
            switch (wParam) {
            case 'B':
                formatMask = CFM_BOLD;
                formatEffect = CFE_BOLD;
                break;
            case 'I':
                formatMask = CFM_ITALIC;
                formatEffect = CFE_ITALIC;
                break;
            case 'U':
                formatMask = CFM_UNDERLINE;
                formatEffect = CFE_UNDERLINE;
                break;
            }
            if (formatMask) {
                bHandled = TRUE;
                // Holding the shortcut must not repeatedly toggle the effect.
                if (lParam & (1L << 30)) {
                    return 0;
                }
                CHARFORMAT2 format { };
                format.cbSize = sizeof(format);
                if (SUCCEEDED(services_->TxSendMessage(EM_GETCHARFORMAT, SCF_SELECTION,
                                                       reinterpret_cast<LPARAM>(&format), nullptr))) {
                    const bool enabled = (format.dwMask & formatMask) && (format.dwEffects & formatEffect);
                    format.dwMask = formatMask;
                    format.dwEffects = enabled ? 0 : formatEffect;
                    LRESULT applied = 0;
                    if (SUCCEEDED(services_->TxSendMessage(EM_SETCHARFORMAT, SCF_SELECTION,
                                                           reinterpret_cast<LPARAM>(&format), &applied))
                        && applied) {
                        CHARRANGE selection { };
                        services_->TxSendMessage(EM_EXGETSEL, 0, reinterpret_cast<LPARAM>(&selection), nullptr);
                        logFont_ = getSelectionFont();
                        onSelectionChanged(selection.cpMin, selection.cpMax, logFont_, getSelectionTextColor());
                        invalidate();
                    }
                }
                return 0;
            }
        }
    }
    if (uMsg == WM_KEYDOWN) {
        if (wParam == VK_ESCAPE) {
            onEditCanceled();
            bHandled = TRUE;
            return 0;
        }
        if (wParam == VK_RETURN && (GetKeyState(VK_CONTROL) & 0x8000)) {
            onEditFinished();
            bHandled = TRUE;
            return 0;
        }
    }

    LRESULT result = 0;
    if (services_)
        services_->TxSendMessage(uMsg, wParam, lParam, &result);
    return result;
}

LRESULT InputBoxControl::OnIme(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL&) {
    LRESULT result = 0;
    if (services_)
        services_->TxSendMessage(uMsg, wParam, lParam, &result);
    return result;
}

LRESULT InputBoxControl::OnContextMenu(UINT, WPARAM, LPARAM lParam, BOOL&) {
    constexpr UINT ID_TEXT_DIRECTION_LTR = 0xF100;
    constexpr UINT ID_TEXT_DIRECTION_RTL = 0xF101;

    int x = GET_X_LPARAM(lParam), y = GET_Y_LPARAM(lParam);

    if (x == -1 && y == -1) {
        POINT pt = caretPos_;
        TxClientToScreen(&pt);
        x = pt.x;
        y = pt.y;
    }
    LRESULT canUndo = 0, canRedo = 0;
    CHARRANGE selection = { 0 };
    LRESULT textLength = 0;
    PARAFORMAT2 paragraphFormat { };
    paragraphFormat.cbSize = sizeof(paragraphFormat);
    paragraphFormat.dwMask = PFM_RTLPARA;

    if (services_) {
        services_->TxSendMessage(EM_CANUNDO, 0, 0, &canUndo);
        services_->TxSendMessage(EM_CANREDO, 0, 0, &canRedo);
        services_->TxSendMessage(EM_EXGETSEL, 0, (LPARAM)&selection, nullptr);
        services_->TxSendMessage(WM_GETTEXTLENGTH, 0, 0, &textLength);
        services_->TxSendMessage(EM_GETPARAFORMAT, 0, (LPARAM)&paragraphFormat, nullptr);
    }

    bool hasSelection = (selection.cpMax > selection.cpMin);
    bool hasText = (textLength > 0);
    bool canPaste = IsClipboardFormatAvailable(CF_TEXT) || IsClipboardFormatAvailable(CF_UNICODETEXT);
    bool isRtl = (paragraphFormat.dwMask & PFM_RTLPARA) && (paragraphFormat.wEffects & PFE_RTLPARA);

    CMenu contextMenu;
    contextMenu.CreatePopupMenu();
    contextMenu.AppendMenu(MF_STRING | (canUndo ? MF_ENABLED : MF_GRAYED), ID_EDIT_UNDO, TR("Undo"));
    contextMenu.AppendMenu(MF_STRING | (canRedo ? MF_ENABLED : MF_GRAYED), ID_EDIT_REDO, TR("Redo"));

    contextMenu.AppendMenu(MF_SEPARATOR);

    contextMenu.AppendMenu(MF_STRING | (hasSelection ? MF_ENABLED : MF_GRAYED), ID_EDIT_CUT,
                           Utf8ToWCstring(_c("editor.context_menu.cut", "Cut")) + CString("\tCtrl+X"));
    contextMenu.AppendMenu(MF_STRING | (hasSelection ? MF_ENABLED : MF_GRAYED), ID_EDIT_COPY,
                           Utf8ToWCstring(_c("editor.context_menu.copy", "Copy")) + CString("\tCtrl+C"));
    contextMenu.AppendMenu(MF_STRING | (canPaste ? MF_ENABLED : MF_GRAYED), ID_EDIT_PASTE,
                           Utf8ToWCstring(_c("editor.context_menu.paste", "Paste")) + CString("\tCtrl+V"));
    contextMenu.AppendMenu(MF_STRING | (hasSelection ? MF_ENABLED : MF_GRAYED), ID_EDIT_DELETE,
                           Utf8ToWCstring(_c("editor.context_menu.delete", "Delete")) + CString("\tDel"));

    contextMenu.AppendMenu(MF_SEPARATOR);

    contextMenu.AppendMenu(MF_STRING | (hasText ? MF_ENABLED : MF_GRAYED), ID_EDIT_SELECT_ALL,
                           TR("Select All") + CString("\tCtrl+A"));

    contextMenu.AppendMenu(MF_SEPARATOR);
    CMenu textDirectionMenu;
    textDirectionMenu.CreatePopupMenu();
    textDirectionMenu.AppendMenu(MF_STRING, ID_TEXT_DIRECTION_LTR, TR("Left to right"));
    textDirectionMenu.AppendMenu(MF_STRING, ID_TEXT_DIRECTION_RTL, TR("Right to left"));
    textDirectionMenu.CheckMenuRadioItem(ID_TEXT_DIRECTION_LTR, ID_TEXT_DIRECTION_RTL,
                                         isRtl ? ID_TEXT_DIRECTION_RTL : ID_TEXT_DIRECTION_LTR, MF_BYCOMMAND);
    contextMenu.AppendMenu(MF_POPUP, reinterpret_cast<UINT_PTR>(textDirectionMenu.Detach()), TR("Text direction"));


    contextMenuOpened_ = true;
    UINT id = contextMenu.TrackPopupMenu(TPM_RETURNCMD | TPM_RIGHTBUTTON, x, y, m_hWnd);
    contextMenuOpened_ = false;

    switch (id) {
    case ID_EDIT_UNDO:
        services_->TxSendMessage(EM_UNDO, 0, 0, nullptr);
        requestContentResize();
        invalidate();
        break;

    case ID_EDIT_REDO:
        services_->TxSendMessage(EM_REDO, 0, 0, nullptr);
        requestContentResize();
        invalidate();
        break;

    case ID_EDIT_CUT:
        services_->TxSendMessage(WM_CUT, 0, 0, nullptr);
        break;

    case ID_EDIT_COPY:
        services_->TxSendMessage(WM_COPY, 0, 0, nullptr);
        break;

    case ID_EDIT_PASTE:
        // SetFocus();
        services_->TxSendMessage(WM_PASTE, 0, 0, nullptr);
        break;

    case ID_EDIT_DELETE:
        services_->TxSendMessage(WM_CLEAR, 0, 0, nullptr);
        break;

    case ID_EDIT_SELECT_ALL:
        services_->TxSendMessage(EM_SETSEL, 0, -1, nullptr);
        break;

    case ID_TEXT_DIRECTION_LTR:
    case ID_TEXT_DIRECTION_RTL:
        {
            PARAFORMAT2 format { };
            format.cbSize = sizeof(format);
            format.dwMask = PFM_RTLPARA | PFM_ALIGNMENT;
            format.wEffects = id == ID_TEXT_DIRECTION_RTL ? PFE_RTLPARA : 0;
            format.wAlignment = id == ID_TEXT_DIRECTION_RTL ? PFA_RIGHT : PFA_LEFT;
            services_->TxSendMessage(EM_SETPARAFORMAT, 0, (LPARAM)&format, nullptr);
            break;
        }

    default:
        break;
    }
    return 0;
}
LRESULT InputBoxControl::OnSetCursor(UINT, WPARAM, LPARAM, BOOL& bHandled) {
    if (contextMenuOpened_) {
        bHandled = TRUE;
        HCURSOR arrow = LoadCursor(nullptr, IDC_ARROW);
        ::SetCursor(arrow);
        return TRUE;
    }

    POINT position { };
    GetCursorPos(&position);
    TxScreenToClient(&position);

    CClientDC hdc(m_hWnd);

    RECT rect = { 0 };
    GetClientRect(&rect);

    services_->OnTxSetCursor(DVASPECT_CONTENT, 0, nullptr, nullptr, hdc, nullptr, &rect, position.x, position.y);

    return 0;
}

LRESULT InputBoxControl::OnGetObject(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled) {
    return 0;
    if ((LONG)lParam == UiaRootObjectId) {
        /*CComQIPtr<IRicheditWindowlessAccessibility> accesibility = services_;
        /* if (accesibility) {
            accesibility->CreateProvider()
        }
        CComQIPtr<IRawElementProviderSimple> pProvider = services_;
        if (pProvider) {
            return UiaReturnRawElementProvider(m_hWnd, wParam, lParam, pProvider);
        }*/
        if (richEditUIA_ && richEditUIA_->GetUiaProvider()) {
            return UiaReturnRawElementProvider(hostWindow_, wParam, lParam, richEditUIA_->GetUiaProvider());
        }
    } else if ((LONG)lParam == OBJID_CLIENT) {
        CComQIPtr<IAccessible> pAcc(services_);
        if (pAcc) {
            return LresultFromObject(IID_IAccessible, wParam, pAcc);
        }
    }
    return 0;
}

LRESULT InputBoxControl::OnDpiChanged(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled) {
    renderTarget_.Release();
    return 0;
}

bool InputBoxControl::InitializeD2D() {
    if (!d2dFactory_) {
        HRESULT hr = D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &d2dFactory_);
        if (FAILED(hr)) {
            d2dMode_ = false;
            return false;
        }
    }

    if (!renderTarget_) {
        int dpi = DPIHelper::GetDpiForWindow(hostWindow_);

        D2D1_RENDER_TARGET_PROPERTIES props = D2D1::RenderTargetProperties(
            D2D1_RENDER_TARGET_TYPE_DEFAULT,
            D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), dpi, dpi);

        HRESULT hr = d2dFactory_->CreateDCRenderTarget(&props, &renderTarget_);
        return SUCCEEDED(hr);
    }
    return true;
}

// IUnknown
STDMETHODIMP InputBoxControl::QueryInterface(REFIID riid, void** ppv) {
    if (!ppv) {
        return E_POINTER;
    }

    *ppv = nullptr;
    if (riid == IID_IUnknown || riid == IID_ITextHost) {
        *ppv = static_cast<ITextHost*>(this); // Windows 7
        AddRef();
        return S_OK;
    }

    // (Windows 8+)
    if (riid == IID_ITextHost2) {
        *ppv = static_cast<ITextHost2*>(this);
        AddRef();
        return S_OK;
    }

    return E_NOINTERFACE;
}

// ITextHost
HDC InputBoxControl::TxGetDC() { return ::GetDC(m_hWnd); }

INT InputBoxControl::TxReleaseDC(HDC hdc) { return ::ReleaseDC(m_hWnd, hdc); }

void InputBoxControl::TxInvalidateRect(LPCRECT prc, BOOL) { invalidate(); }

void InputBoxControl::TxViewChange(BOOL fUpdate) {
    if (fUpdate)
        invalidate();
}

BOOL InputBoxControl::TxCreateCaret(HBITMAP hbmp, INT xWidth, INT yHeight) {
    if (systemCaretCreated_) {
        ::DestroyCaret();
        systemCaretCreated_ = false;
        systemCaretVisible_ = false;
    }

    systemCaretCreated_ = ::CreateCaret(m_hWnd, nullptr, std::max(1, xWidth), std::max(1, yHeight));
    if (systemCaretCreated_) {
        ::SetCaretPos(systemCaretPos_.x, systemCaretPos_.y);
        if (caretVisible_) {
            systemCaretVisible_ = ::ShowCaret(m_hWnd);
        }
    }

    caretWidth_ = xWidth;
    caretHeight_ = yHeight;

    caretCreated_ = true;
    if (d2dMode_) {
        if (caretBitmap_ != hbmp) {
            d2dCaretBitmap_.Release();
        }

        if (hbmp == reinterpret_cast<HBITMAP>(0x120)) {
            caretBitmap_ = nullptr;

        } else {
            caretBitmap_ = hbmp;
        }
    }
    return TRUE;
}

BOOL InputBoxControl::TxShowCaret(BOOL fShow) {
    caretVisible_ = fShow;
    if (fShow) {
        if (systemCaretCreated_ && !systemCaretVisible_) {
            systemCaretVisible_ = ::ShowCaret(m_hWnd);
        }
        caretBlinkOn_ = true;
        SetTimer(CARET_TIMER_ID, GetCaretBlinkTime(), nullptr);
    } else {
        if (systemCaretVisible_) {
            ::HideCaret(m_hWnd);
            systemCaretVisible_ = false;
        }
        KillTimer(CARET_TIMER_ID);
    }
    invalidate();
    return TRUE;
}

BOOL InputBoxControl::TxSetCaretPos(INT x, INT y) {
    systemCaretPos_ = { x, y };
    if (systemCaretCreated_) {
        ::SetCaretPos(x, y);
    }

    int dpi = DPIHelper::GetDpiForWindow(m_hWnd);

    caretPos_ = { x, y };
    invalidate();
    return TRUE;
}

BOOL InputBoxControl::TxSetTimer(UINT idTimer, UINT uTimeout) { return SetTimer(idTimer, uTimeout) != 0; }
void InputBoxControl::TxKillTimer(UINT idTimer) {
    if (IsWindow())
        KillTimer(idTimer);
}

void InputBoxControl::TxSetCapture(BOOL fCapture) {
    // Canvas owns capture while forwarding a text selection drag.
}

BOOL InputBoxControl::TxScreenToClient(LPPOINT point) {
    if (!canvas_) {
        return ::ScreenToClient(m_hWnd, point);
    }
    if (!::ScreenToClient(GetParent(), point)) {
        return FALSE;
    }
    const POINT imagePoint = canvas_->clientToImage(*point);
    *point = { imagePoint.x - canvasOrigin_.x, imagePoint.y - canvasOrigin_.y };
    return TRUE;
}

BOOL InputBoxControl::TxClientToScreen(LPPOINT point) {
    if (!canvas_) {
        return ::ClientToScreen(m_hWnd, point);
    }
    *point = canvas_->imageToClient({ point->x + canvasOrigin_.x, point->y + canvasOrigin_.y });
    return ::ClientToScreen(GetParent(), point);
}

void InputBoxControl::TxSetFocus() { ::SetFocus(m_hWnd); }

void InputBoxControl::TxSetCursor(HCURSOR hcur, BOOL fText) {
    cursor_ = hcur;
    ::SetCursor(hcur ? hcur : ::LoadCursor(nullptr, IDC_ARROW));
}

HRESULT InputBoxControl::TxGetClientRect(LPRECT prc) {
    GetClientRect(&clientRect_);
    *prc = clientRect_;
    return S_OK;
}

HRESULT InputBoxControl::TxGetExtent(LPSIZEL lpExtent) {
    int dpi = DPIHelper::GetDpiForWindow(m_hWnd);
    /*lpExtent->cx = MulDiv(clientRect_.right - clientRect_.left, 2540, dpi);
    lpExtent->cy = MulDiv(clientRect_.bottom - clientRect_.top, 2540, dpi);*/

    // lpExtent->cx = lpExtent->cy = 0;
    return E_NOTIMPL;
}

HRESULT InputBoxControl::TxGetViewInset(LPRECT prc) {
    if (!prc) {
        return E_POINTER;
    }

    constexpr int MIN_HORIZONTAL_PADDING = 4;
    constexpr int HIMETRIC_UNITS_PER_INCH = 2540;
    const int dpi = DPIHelper::GetDpiForWindow(m_hWnd);
    const int fontHeight = std::abs(logFont_.lfHeight);
    const int horizontalPadding = (std::max)(MIN_HORIZONTAL_PADDING, fontHeight / 4);
    const LONG horizontalInset = MulDiv(horizontalPadding, HIMETRIC_UNITS_PER_INCH, dpi);
    SetRect(prc, horizontalInset, 0, horizontalInset, 0);
    return S_OK;
}

HRESULT InputBoxControl::OnTxCharFormatChange(CONST CHARFORMATW* pCF) {
    if (pCF) {
        DWORD mask = pCF->dwMask;

        // Text color.
        if (mask & CFM_COLOR) {
            textColor_ = pCF->crTextColor;
            charFormat_.crTextColor = pCF->crTextColor;
            charFormat_.dwMask |= CFM_COLOR;
        }

        // Font name.
        if (mask & CFM_FACE) {
            wcsncpy_s(charFormat_.szFaceName, pCF->szFaceName, _TRUNCATE);
            wcsncpy_s(logFont_.lfFaceName, pCF->szFaceName, _TRUNCATE);
            charFormat_.dwMask |= CFM_FACE;
        }

        // Font size.
        if (mask & CFM_SIZE) {
            charFormat_.yHeight = pCF->yHeight;
            charFormat_.dwMask |= CFM_SIZE;

            // Update LOGFONT.
            int dpi = DPIHelper::GetDpiForWindow(m_hWnd);
            int pointSize = pCF->yHeight / 20; // yHeight is measured in twips (1/20 of a point).
            logFont_.lfHeight = -MulDiv(pointSize, dpi, 72);
        }

        // Text styles (bold, italic, underline, and strikethrough).
        if (mask & (CFM_BOLD | CFM_ITALIC | CFM_UNDERLINE | CFM_STRIKEOUT)) {
            charFormat_.dwEffects = pCF->dwEffects;
            charFormat_.dwMask |= (mask & (CFM_BOLD | CFM_ITALIC | CFM_UNDERLINE | CFM_STRIKEOUT));

            // Update LOGFONT.
            logFont_.lfWeight = (pCF->dwEffects & CFE_BOLD) ? FW_BOLD : FW_NORMAL;
            logFont_.lfItalic = (pCF->dwEffects & CFE_ITALIC) ? TRUE : FALSE;
            logFont_.lfUnderline = (pCF->dwEffects & CFE_UNDERLINE) ? TRUE : FALSE;
            logFont_.lfStrikeOut = (pCF->dwEffects & CFE_STRIKEOUT) ? TRUE : FALSE;
        }

        // Character set.
        if (mask & CFM_CHARSET) {
            charFormat_.bCharSet = pCF->bCharSet;
            charFormat_.dwMask |= CFM_CHARSET;
            logFont_.lfCharSet = pCF->bCharSet;
        }

        // Protected text.
        if (mask & CFM_PROTECTED) {
            if (pCF->dwEffects & CFE_PROTECTED) {
                charFormat_.dwEffects |= CFE_PROTECTED;
            } else {
                charFormat_.dwEffects &= ~CFE_PROTECTED;
            }
            charFormat_.dwMask |= CFM_PROTECTED;
        }

        // Link.
        if (mask & CFM_LINK) {
            if (pCF->dwEffects & CFE_LINK) {
                charFormat_.dwEffects |= CFE_LINK;
            } else {
                charFormat_.dwEffects &= ~CFE_LINK;
            }
            charFormat_.dwMask |= CFM_LINK;
        }

        // Offset (superscript/subscript text).
        if (mask & CFM_OFFSET) {
            charFormat_.yOffset = pCF->yOffset;
            charFormat_.dwMask |= CFM_OFFSET;
        }
    }
    return S_OK;
}
HRESULT InputBoxControl::TxGetPropertyBits(DWORD dwMask, DWORD* pdwBits) {
    DWORD bits
        = TXTBIT_RICHTEXT | TXTBIT_MULTILINE | TXTBIT_USECURRENTBKG | TXTBIT_CLIENTRECTCHANGE | TXTBIT_SAVESELECTION;
    if (wordWrap_) {
        bits |= TXTBIT_WORDWRAP;
    }
    if (d2dMode_) {
        bits |= TXTBIT_D2DDWRITE | TXTBIT_D2DSUBPIXELLINES;
    }

    *pdwBits = bits & dwMask;
    return S_OK;
}
HRESULT InputBoxControl::TxNotify(DWORD iNotify, void* pv) {
    switch (iNotify) {
    case EN_CHANGE:
        {
            const std::wstring currentText = getPlainText();
            const bool textChanged = currentText != lastPlainText_;
            lastPlainText_ = currentText;
            onTextChanged(L"");
            if (textChanged) {
                requestContentResize();
            }
            break;
        }
    case EN_REQUESTRESIZE:
        {
            if (!acceptRequestedResize_ || isResizing_) {
                break;
            }
            acceptRequestedResize_ = false;
            auto* rr = static_cast<REQRESIZE*>(pv);
            CRect windowRect;
            GetClientRect(&windowRect);
            int w = rr->rc.right - rr->rc.left;
            int h = rr->rc.bottom - rr->rc.top;
            SetWindowPos(0, 0, 0, w, h, SWP_NOMOVE | SWP_NOACTIVATE | SWP_NOZORDER);
            onResized(w, h);
            if (!autoVerticalScroll_) {
                POINT scrollPosition { };
                services_->TxSendMessage(EM_SETSCROLLPOS, 0, reinterpret_cast<LPARAM>(&scrollPosition), nullptr);
            }
            break;
        }
    case EN_SELCHANGE:
        {
            auto* sc = reinterpret_cast<SELCHANGE*>(pv);
            logFont_ = getSelectionFont();
            onSelectionChanged(sc->chrg.cpMin, sc->chrg.cpMax, logFont_, getSelectionTextColor());
            break;
        }
    default:
        break;
    }
    return S_OK;
}

HRESULT InputBoxControl::TxGetWindow(HWND* phwnd) {
    *phwnd = m_hWnd;
    return S_OK;
}

HRESULT InputBoxControl::TxDestroyCaret() {
    if (systemCaretCreated_) {
        ::DestroyCaret();
        systemCaretCreated_ = false;
        systemCaretVisible_ = false;
    }
    caretBitmap_ = 0;
    caretCreated_ = false;
    d2dCaretBitmap_.Release();
    return S_OK;
}

HCURSOR InputBoxControl::TxSetCursor2(HCURSOR hcur, BOOL) {
    HCURSOR res = cursor_;
    cursor_ = hcur;
    SetCursor(cursor_);
    return res;
}

HRESULT InputBoxControl::TxGetEditStyle(DWORD dwItem, DWORD* pdwData) {
    if (!pdwData)
        return E_POINTER;
    // dwItem: GETESTYLE_* (see TextServ.h). Return the basic flags.
    *pdwData = ES_MULTILINE | ES_NOHIDESEL | ES_WANTRETURN;
    if (autoVerticalScroll_) {
        *pdwData |= ES_AUTOVSCROLL;
    }
    return S_OK;
}

HRESULT InputBoxControl::TxGetWindowStyles(DWORD* pdwStyle, DWORD* pdwExStyle) {
    if (pdwStyle)
        *pdwStyle = WS_CHILD | WS_TABSTOP | WS_CLIPSIBLINGS;
    if (pdwExStyle)
        *pdwExStyle = 0;
    return S_OK;
}

void InputBoxControl::setHostWindow(HWND wnd) { hostWindow_ = wnd; }

std::unique_ptr<Gdiplus::Bitmap> InputBoxControl::prepareBackground(Gdiplus::Bitmap* source, const Gdiplus::Rect& rc) {
    // Create a temporary bitmap for conversion.
    auto tempBitmap = std::make_unique<Gdiplus::Bitmap>(rc.Width, rc.Height, PixelFormat32bppPARGB);
    Gdiplus::Graphics tempGraphics(tempBitmap.get());
    tempGraphics.Clear(Gdiplus::Color::Transparent);
    // Copy the required area.
    tempGraphics.DrawImage(source, Gdiplus::Rect(0, 0, rc.Width, rc.Height), rc.X, rc.Y, rc.Width, rc.Height,
                           Gdiplus::UnitPixel);

    return tempBitmap;
}

}
