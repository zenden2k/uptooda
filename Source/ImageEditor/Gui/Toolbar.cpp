#include "Toolbar.h"

#include "OptionsPanel.h"

#include <strsafe.h>

#include "Core/Logging.h"
#include "3rdpart/GdiPlusH.h"
#include "Gui/GuiTools.h"
#include "3rdpart/RoundRect.h"
#include "resource.h"
#include "Core/Images/Utils.h"
#include "Func/WinUtils.h"
#include "Core/i18n/Translator.h"
#include "Gui/Helpers/DPIHelper.h"

namespace ImageEditor {

constexpr auto kItemMargin = 3;
constexpr auto kItemHorPadding = 5;
constexpr auto kVertItemHorPadding = 4;
constexpr auto kItemVertPadding = 3;
constexpr auto kIconSize = 20;
constexpr int BUTTON_BORDER_GRAY = 195;
constexpr int BUTTON_RADIUS = 4;
constexpr auto kTinyDropdownIconSize = 9;
constexpr auto kDropdownIconSize = 16;

Toolbar::Toolbar(Toolbar::Orientation orientation, bool showOptionsToggle) {
    using namespace Gdiplus;
    orientation_ = orientation;
    showOptionsToggle_ = showOptionsToggle;
    selectedItemIndex_ = -1;
    trackMouse_ = false;
    //dropDownIcon_ = ImageUtils::BitmapFromResource(GetModuleHandle(0), MAKEINTRESOURCE(IDB_DROPDOWNICONPNG),_T("PNG"));

    memset(&buttonsRect_, 0, sizeof(buttonsRect_));
    textRenderingHint_ = Gdiplus::TextRenderingHintSystemDefault;
    oldSelectedBm_ = nullptr;
    itemMargin_ = 0;
    itemHorPadding_ = 0;
    itemVertPadding_ = 0;
    iconSizeX_ = 0;
    iconSizeY_ = 0;
    movable_ = true;
    showButtonText_ = true;
    moveParent_ = false;
}

Toolbar::~Toolbar()
{
    if (!backBufferDc_.IsNull()) {
        backBufferDc_.SelectBitmap(oldSelectedBm_);
    }
    if (!backBuffer_.IsNull()) {
        backBuffer_.DeleteObject();
    }
}

bool Toolbar::Create(HWND parent, bool topMost, bool child, COLORREF backgroundColor, bool roundedBorder)
{
    RECT rc = {0, 0, 1,1};

    if ( orientation_ == orHorizontal ) {
        rc.left = 60;
        rc.right = 70;
    } else {
        rc.top = 60;
        rc.bottom = 70;
    }

    // Move toolbars to the top left corner of parent window in fullscreen mode
    if (!child) {
        CRect parentRect;
        ::GetWindowRect(parent, parentRect);
        OffsetRect(&rc, parentRect.left, parentRect.top);
    }

    transparentColor_.SetFromCOLORREF(backgroundColor);
    roundedBorder_ = roundedBorder;
    DWORD style, exStyle;
    if (child) {
        style = WS_CHILD | WS_CLIPCHILDREN;
        exStyle = 0;
    } else {
        style = WS_POPUP | WS_CLIPCHILDREN | WS_CLIPSIBLINGS;
        exStyle = WS_EX_LAYERED | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW;
        if (topMost) {
            exStyle |= WS_EX_TOPMOST;
        }
    }

    movable_ = !child;

    HWND wnd = TParent::Create(parent, rc, _T("ImageEditor Toolbar"), style, exStyle);
    if ( !wnd ) {
        LOG(ERROR) << WinUtils::GetLastErrorAsString();
        return false;
    }

    return true;
}

int Toolbar::addButton(const Item& item)
{
    buttons_.push_back(item);
    return buttons_.size()-1;
}

int Toolbar::getItemAtPos(int clientX, int clientY) const
{
    POINT pt = {clientX, clientY};
    for (size_t i = 0; i < buttons_.size(); i++) {
        if ( PtInRect(&buttons_[i].rect,pt ) ) {
            return i;
        }
    }
    return -1;
}

int Toolbar::getItemIndexByCommand(int command) const
{
    for (size_t i = 0; i < buttons_.size(); i++) {
        if (buttons_[i].command == command ) {
            return i;
        }
    }
    return -1;
}

Toolbar::Item* Toolbar::getItem(int index)
{
    return &buttons_[index];
}

void Toolbar::repaintItem(int index)
{
    Item item = buttons_[index];
    InvalidateRect(&item.rect, false);
}

void Toolbar::clickButton(int index)
{
    if ( index < 0 || index >= static_cast<int>(buttons_.size()) ) {
        LOG(ERROR) << "Out of range";
    }
    Item& item = buttons_[index];
    selectedItemIndex_ = index;
    if ( item.checkable ) {

        item.isChecked = item.group!=-1|| !item.isChecked;
        //item.state = item.isChecked ? isChecked : isNormal;
    } else {
        //item.state = isNormal;
    }
    if ( item.group != -1 ) {

        // Uncheck all other buttons with same group id
        for (size_t i = 0; i < buttons_.size(); i++) {
            if ( i != static_cast<size_t>(index) && buttons_[i].group == item.group && buttons_[i].checkable && buttons_[i].isChecked ) {
                buttons_[i].isChecked  = false;
                buttons_[i].state = isNormal;
                InvalidateRect(&buttons_[i].rect, FALSE);
            }
        }
    }

    InvalidateRect(&item.rect, FALSE);
}

LRESULT Toolbar::OnCreate(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/)
{
    LONG lStyle = ::GetWindowLong(m_hWnd, GWL_STYLE);
    if ( lStyle & WS_CHILD ) {
        //transparentColor_.SetFromCOLORREF(GetSysColor(COLOR_APPWORKSPACE));
    } else {
        SetLayeredWindowAttributes(m_hWnd, RGB(transparentColor_.GetR(),transparentColor_.GetG(),transparentColor_.GetB()),225,LWA_COLORKEY/*| LWA_ALPHA*/);
    }
    //lStyle &= ~(WS_CAPTION /*| WS_THICKFRAME | WS_MINIMIZE | WS_MAXIMIZE | WS_SYSMENU*/);
    //::SetWindowLong(m_hWnd, GWL_STYLE, lStyle);
    CClientDC hdc(m_hWnd);
    int dpiX = DPIHelper::GetDpiForWindow(m_hWnd);
    int dpiY = dpiX;

    setDPI(dpiX, dpiY);

    backBufferDc_.CreateCompatibleDC(hdc);

    updateTextRenderingHint();

    tooltip_.Create(m_hWnd, rcDefault, nullptr, WS_POPUP | TTS_NOPREFIX | TTS_ALWAYSTIP, WS_EX_TOPMOST);
    tooltip_.SetWindowPos(HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);

    if (showOptionsToggle_)
        toggle_.create(m_hWnd, ID_TOGGLE_OPTIONS, OptionsAction::SHOW_DOCKED, false);
    return 0;
}

int Toolbar::firstItemY() const {
    return itemMargin_ + (showOptionsToggle_ ? MulDiv(OptionsButton::HEIGHT, dpiY_, 96) + itemMargin_ : 0);
}

void Toolbar::setOptionsAction(std::optional<OptionsAction> action) {
    if (!toggle_.IsWindow())
        return;
    if (action)
        toggle_.setAction(*action);
    toggle_.EnableWindow(action.has_value());
}

void OptionsButton::create(HWND parent, UINT id, OptionsAction action, bool tabStop) {
    CButton button;
    button.Create(parent, CRect(0, 0, 0, 0), nullptr, WS_CHILD | WS_VISIBLE | BS_OWNERDRAW | (tabStop ? WS_TABSTOP : 0),
                  0, id);
    SubclassWindow(button);
    tooltip_.Create(parent, rcDefault, nullptr, WS_POPUP | TTS_NOPREFIX | TTS_ALWAYSTIP, WS_EX_TOPMOST);
    tooltip_.AddTool(m_hWnd, L"");
    setAction(action);
}

void OptionsButton::setAction(OptionsAction action) {
    if (action == action_ && GetWindowTextLength())
        return;
    action_ = action;
    CString hint;
    switch (action) {
    case OptionsAction::DOCK:
        hint = TR("Dock options");
        break;
    case OptionsAction::UNDOCK:
        hint = TR("Undock options");
        break;
    case OptionsAction::SHOW_DOCKED:
    case OptionsAction::SHOW_FLOATING:
        hint = TR("Show options");
        break;
    case OptionsAction::HIDE:
        hint = TR("Hide options");
        break;
    }
    SetWindowText(hint);
    tooltip_.UpdateTipText(hint.GetString(), m_hWnd);
    Invalidate(FALSE);
}

void OptionsButton::invoke(HWND editor) const {
    ::SendMessage(editor, MTBM_OPTIONS_ACTION, static_cast<WPARAM>(action_), 0);
}

LRESULT OptionsButton::onMouse(UINT message, WPARAM, LPARAM, BOOL& handled) {
    handled = FALSE;
    const bool hovered = message == WM_MOUSEMOVE;
    if (hovered != hovered_) {
        if (hovered) {
            TRACKMOUSEEVENT track { sizeof(track), TME_LEAVE, m_hWnd };
            ::TrackMouseEvent(&track);
        }
        hovered_ = hovered;
        Invalidate(FALSE);
    }
    return 0;
}

LRESULT Toolbar::onToggleOptions(WORD, WORD, HWND, BOOL&) {
    if (toggle_.IsWindowEnabled())
        toggle_.invoke(GetParent());
    return 0;
}

LRESULT Toolbar::onPositionChanged(UINT, WPARAM, LPARAM, BOOL& handled) {
    handled = FALSE;
    if (showOptionsToggle_ && toggle_.IsWindow())
        ::SendMessage(GetParent(), MTBM_TOOLBAR_MOVED, 0, 0);
    return 0;
}

LRESULT Toolbar::OnActivate(UINT /*uMsg*/, WPARAM wParam, LPARAM lParam, BOOL& bHandled)
{
    /*if ( wParam == WA_CLICKACTIVE  || wParam == WA_ACTIVE) {
        ::SetActiveWindow((HWND)lParam);
        bHandled = true;
    }*/
    return 0;
}


LRESULT Toolbar::OnPaint(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& bHandled)
{
    using namespace Gdiplus;
    CDC &dc = backBufferDc_;

    CRect clientRect;
    bHandled = true;
    GetClientRect(&clientRect);
    Gdiplus::Graphics gr(dc);
    gr.SetInterpolationMode(InterpolationModeHighQualityBicubic );
    gr.SetPageUnit(Gdiplus::UnitPixel);
    gr.SetTextRenderingHint(textRenderingHint_);

    Rect rect(0, 0, clientRect.right, clientRect.bottom);
    SolidBrush br1(transparentColor_);
    gr.FillRectangle(&br1, rect);
    Color border;
    border.SetFromCOLORREF(BORDER_COLOR);
    Pen p(border);

    auto brushRectWidth = static_cast<float>(buttonsRect_.right);
    auto brushRectHeight = static_cast<float>(buttonsRect_.bottom);

    if (orientation_ == orHorizontal) {
        brushRectHeight = brushRectHeight / 2.0f;
    } else {
        brushRectWidth = brushRectWidth / 2.0f;
    }
    LinearGradientBrush br(
        RectF(float(0), float(-0.5 ), brushRectWidth, brushRectHeight),
        Color(231,231,231),Color(248,248,248),
        orientation_ == orHorizontal ? LinearGradientModeVertical : LinearGradientModeHorizontal
    );
    //br.SetWrapMode(orientation_ == orHorizontal ? WrapModeTileFlipX : WrapModeTileFlipY);
    br.SetWrapMode(WrapModeTileFlipX);

    rect = Rect( 0, 0, buttonsRect_.right, buttonsRect_.bottom);
    rect.Width--;
    rect.Height --;

    //Gdiplus::SolidBrush br(Color(200,2,146,209));

    gr.SetSmoothingMode(GetStyle()&WS_CHILD ? SmoothingModeAntiAlias : SmoothingModeDefault);
    if (roundedBorder_) {
        ImageUtils::DrawRoundedRectangle(&gr, rect, CORNER_DIAMETER, &p, &br);
    } else {
        gr.FillRectangle(&br, rect);
        gr.DrawRectangle(&p, rect);
    }

    //

    gr.SetSmoothingMode(SmoothingModeAntiAlias);

    //gr.FillRectangle(&br,rect);
    int x = itemMargin_;
    int y = firstItemY();
    for (size_t i = 0; i < buttons_.size(); i++) {
        SIZE s = CalcItemSize(&gr, i, x, y);
        drawItem(i, &gr, x, y);

        if ( orientation_ == orHorizontal ) {
            x += s.cx + itemMargin_;
        } else {
            y += s.cy + itemMargin_;
        }
        //y+= s.cy;cli
    }

    if (roundedBorder_ && !(GetStyle() & WS_CHILD)) { // Fix artifacts at the rounded edge.
        SolidBrush br(transparentColor_);
        gr.SetPixelOffsetMode(PixelOffsetModeHighQuality);
        gr.FillRectangle(&br, Rect(buttonsRect_.right - 1, buttonsRect_.bottom - 1, 1, 1));
    }

    CPaintDC realDc(m_hWnd);
    realDc.BitBlt(0, 0, clientRect.Width(), clientRect.Height(), dc, 0, 0, SRCCOPY);

    return 0;
}

LRESULT Toolbar::OnMouseMove(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM lParam, BOOL& /*bHandled*/)
{
    int xPos = GET_X_LPARAM(lParam);
    int yPos = GET_Y_LPARAM(lParam);

    if(!trackMouse_) // Capturing mouse
    {
        TRACKMOUSEEVENT tme;
        tme.cbSize = sizeof(TRACKMOUSEEVENT);
        tme.dwFlags = TME_LEAVE;
        tme.hwndTrack = m_hWnd;
        ::_TrackMouseEvent(&tme); // We want to receive WM_MOUSELEAVE message
        trackMouse_ = true;
    }

    if (selectedItemIndex_ != -1) {
        const auto& button = buttons_[selectedItemIndex_];
        if (button.state == isDropDown) {
            return 0;
        }
    }

    int oldSelectedIndex  = selectedItemIndex_;

    selectedItemIndex_ = getItemAtPos(xPos, yPos);

    if (oldSelectedIndex != selectedItemIndex_ ) {
        if (selectedItemIndex_ != -1) {
            auto& button = buttons_[selectedItemIndex_];
            if (button.enabled) {
                buttons_[selectedItemIndex_].state = isHover;
                InvalidateRect(&buttons_[selectedItemIndex_].rect, false);
            }
        }
        if (oldSelectedIndex != -1) {
            auto& button = buttons_[oldSelectedIndex];
            button.state = isNormal;
            InvalidateRect(&button.rect, false);
        }
    }
    return 0;
}

LRESULT Toolbar::OnMouseLeave(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM lParam, BOOL& /*bHandled*/)
{
    /*int xPos = GET_X_LPARAM(lParam);
    int yPos = GET_Y_LPARAM(lParam); */
    trackMouse_ = false;
    if (selectedItemIndex_ >= 0 && selectedItemIndex_ < buttons_.size()) {
        const auto& button = buttons_[selectedItemIndex_];
        if (button.state == isDropDown) {
            return 0;
        }
        
        buttons_[selectedItemIndex_].state = isNormal;

        InvalidateRect(&buttons_[selectedItemIndex_].rect, false);
        selectedItemIndex_ = -1;
        trackMouse_ = false;
    }

    return 0;
}

LRESULT Toolbar::OnLButtonDown(UINT /*uMsg*/, WPARAM wParam, LPARAM lParam, BOOL& bHandled)
{
    int xPos = GET_X_LPARAM(lParam);
    int yPos = GET_Y_LPARAM(lParam);
    bool moveParent = moveParent_;
    HWND parent = GetParent();

    selectedItemIndex_ = getItemAtPos(xPos, yPos);

    if (selectedItemIndex_ != -1) {
        Item& item = buttons_[selectedItemIndex_];
        if (item.enabled) {
            if (item.type == Toolbar::itComboButton && isPointInComboButtonDropdownArea(xPos, yPos, item)) {
                item.state = isDropDown;
            } else if (item.type == Toolbar::itTinyCombo) {
                if (isPointInTinyComboButtonDropdownArea(xPos, yPos, item)) {
                    item.state = isDropDown;
                } else {
                    SetTimer(kTinyComboDropdownTimer, 600);
                    item.state = isDown;
                }
            } else {
                item.state = isDown;
            }

            moveParent = moveParent && item.itemDelegate && !item.itemDelegate->needClick();

            InvalidateRect(&item.rect, false);

            if (item.state == isDropDown && (item.type == Toolbar::itComboButton || item.type == Toolbar::itTinyCombo)) {
                // Showing a popup menu in the parent class
                ::SendMessage(parent, MTBM_DROPDOWNMOUSEDOWN, (WPARAM)&item, (LPARAM)m_hWnd);
                // Restoring button state
                item.state = isNormal;
                InvalidateRect(&item.rect, false);
            }   
        }
    }

    if (moveParent) {
        ReleaseCapture();
        SendMessage(parent, WM_NCLBUTTONDOWN, HTCAPTION, 0);
    }

    return 0;
}

LRESULT Toolbar::OnTimer(UINT /*uMsg*/, WPARAM wParam, LPARAM /*lParam*/, BOOL& /*bHandled*/)
{
    if (wParam == kTinyComboDropdownTimer && selectedItemIndex_ != -1) {
        Item& item = buttons_[selectedItemIndex_];
        if (item.type == Toolbar::itTinyCombo) {
            ::PostMessage(GetParent(), MTBM_DROPDOWNMOUSEDOWN, (WPARAM)&item,(LPARAM)m_hWnd);
        }
    }
    KillTimer(kTinyComboDropdownTimer);
    return 0;
}

LRESULT Toolbar::OnLButtonUp(UINT /*uMsg*/, WPARAM wParam, LPARAM lParam, BOOL& bHandled)
{
    int xPos = GET_X_LPARAM(lParam);
    int yPos = GET_Y_LPARAM(lParam);
    RECT clientRect;
    KillTimer(kTinyComboDropdownTimer);
    GetClientRect(&clientRect);
    POINT pt = { xPos, yPos };
    if (!::PtInRect(&clientRect, pt))  {
        return 0;
    }
    if (selectedItemIndex_ != -1) {
        selectedItemIndex_ = getItemAtPos(xPos, yPos);
        if (selectedItemIndex_ < 0)
            return 0;
        Item& item = buttons_[selectedItemIndex_];

        if (item.enabled) {
            if (item.itemDelegate) {
                clickButton(selectedItemIndex_);
                item.itemDelegate->OnClick(xPos, yPos, dpiScaleX_, dpiScaleY_);
            } else {
                HWND parent = GetParent();
                
                bool isDropDownArea = false;

                if (item.type == Toolbar::itComboButton) {
                    isDropDownArea = isPointInComboButtonDropdownArea(xPos, yPos, item);
                } else if (item.type == Toolbar::itTinyCombo) {
                    isDropDownArea = isPointInTinyComboButtonDropdownArea(xPos, yPos, item);
                }
                
                if (isDropDownArea) {
                    ::SendMessage(parent, MTBM_DROPDOWNCLICKED, (WPARAM)&item, (LPARAM)m_hWnd);
                } else {
                    ::SendMessage(parent, WM_COMMAND, MAKEWPARAM(item.command, BN_CLICKED), (LPARAM)m_hWnd);
                    selectedItemIndex_ = -1;
                    OnMouseMove(WM_MOUSEMOVE, wParam, lParam, bHandled);      
                }               
            }
        } else {
            selectedItemIndex_ = -1;
        }
    }

    return 0;
}


LRESULT Toolbar::OnRButtonDown(UINT /*uMsg*/, WPARAM wParam, LPARAM lParam, BOOL& bHandled) {
    const int xPos = GET_X_LPARAM(lParam);
    const int yPos = GET_Y_LPARAM(lParam);

    selectedItemIndex_ = getItemAtPos(xPos, yPos);
    if (selectedItemIndex_ == -1) {
        return 0;
    }

    Item& item = buttons_[selectedItemIndex_];
    if (item.type == Toolbar::itTinyCombo) {
        item.state = isDropDown;
        InvalidateRect(&item.rect, false);
        HWND parent = GetParent();
        ::SendMessage(parent, MTBM_DROPDOWNMOUSEDOWN, (WPARAM)&item, (LPARAM)m_hWnd);

        item.state = isNormal;
        selectedItemIndex_ = -1;
        InvalidateRect(&item.rect, false);
    }
    return 0;
}

LRESULT Toolbar::OnRButtonUp(UINT /*uMsg*/, WPARAM wParam, LPARAM lParam, BOOL& bHandled)
{
    return 0;
}

LRESULT Toolbar::OnEraseBackground(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& bHandled)
{
    return 1; // avoid flicker
}

LRESULT Toolbar::OnNcHitTest(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& bHandled)
{
    bHandled = false;
    if (movable_ && ::GetKeyState(VK_MENU) & 0x8000) {
        // User can drag toolbars with ALT pressed
        bHandled = true;
        return HTCAPTION;
    }
    return 0;
}

SIZE Toolbar::CalcItemSize(Gdiplus::Graphics* gr, int index, int x, int y, bool expand) {
    using namespace Gdiplus;
    SIZE res={0,0};
    Item &item = buttons_[index];

    if (item.itemDelegate) {
        return item.itemDelegate->CalcItemSize(item, x, y, dpiScaleX_, dpiScaleY_);
    }

    if (showButtonText_ && item.title.GetLength()) {
        PointF origin(0,0);
        RectF textBoundingBox;
        if (  gr->MeasureString(item.title, item.title.GetLength(), font_.get(), origin, &textBoundingBox) == Ok ) {
            res.cx = static_cast<LONG>(textBoundingBox.Width);
            res.cy = static_cast<LONG>(textBoundingBox.Height);
        }
    }

    if (item.icon) {
        res.cx += iconSizeX_ + ((item.title.IsEmpty() || item.type == itTinyCombo) ? 0 : itemHorPadding_);
        res.cy = std::max<int>(iconSizeY_, res.cy);
    }

    if (item.type == itComboButton) {
        res.cx += static_cast<int>(kDropdownIconSize * dpiScaleX_);
    } else if (item.type == itTinyCombo) {
        //res.cx += static_cast<int>(kTinyDropdownIconSize * dpiScaleX_);
    }

    res.cx += itemHorPadding_ * 2;
    res.cy += itemVertPadding_ * 2;

    if (expand) {
        if (orientation_ == orVertical) {
            res.cx = max(res.cx, buttonsRect_.right - buttonsRect_.left - itemMargin_ * 2);
        } else {
            res.cy = max(res.cy, buttonsRect_.bottom - buttonsRect_.top - itemMargin_ * 2);
        }
    }

    return res;
}

int Toolbar::AutoSize() {
    int width = 0;
    int height = 0;
    CClientDC dc(m_hWnd);
    Gdiplus::Graphics gr(dc);

    if (!dpiScaleX_ || !dpiScaleY_) {
        setDPI(dc.GetDeviceCaps(LOGPIXELSX), dc.GetDeviceCaps(LOGPIXELSY));
    }

    int x = itemMargin_;
    int y = firstItemY();

    for (size_t i = 0; i < buttons_.size(); i++) {
        SIZE s = CalcItemSize(&gr, i, x, y);
        Item& item = buttons_[i];
        //Gdiplus::RectF bounds(static_cast<Gdiplus::REAL>(x), static_cast<Gdiplus::REAL>(y), float(s.cx), float(s.cy));
        item.rect.left = x;
        item.rect.top = y;
        item.rect.right = s.cx + x;
        item.rect.bottom = s.cy + y;

        if (orientation_ == orHorizontal) {
            x += s.cx + itemMargin_;
            width = x;
            height = std::max<int>(s.cy + itemMargin_ * 2, height);
        }
        else {
            y += s.cy + itemMargin_;
            height = y;
            width = std::max<int>(s.cx + itemMargin_ * 2, width);
        }
    }

    SetWindowPos(0, 0, 0, width, height, SWP_NOMOVE | SWP_NOZORDER);

    GetClientRect(&buttonsRect_);

    for (size_t i = 0; i < buttons_.size(); i++) {
        const RECT& rc = buttonsRect_;
        Item& item = buttons_[i];
        if (orientation_ == orVertical) {
            int width = std::max(item.rect.right - item.rect.left, rc.right - itemMargin_ * 2);
            item.rect.right = width + item.rect.left;
        } else {
            int height = std::max(item.rect.bottom - item.rect.top, rc.bottom - itemMargin_ * 2);
            item.rect.bottom = height + item.rect.top;
        }
    }

    if (toggle_.IsWindow()) {
        toggle_.MoveWindow(itemMargin_, itemMargin_, width - 2 * itemMargin_, firstItemY() - 2 * itemMargin_);
    }

    for (size_t i = 0; i < buttons_.size(); i++) {
        CreateToolTipForItem(i);
    }
    tooltip_.SetMaxTipWidth(MulDiv(300, dpiX_, USER_DEFAULT_SCREEN_DPI));

    CRect clientRect;
    GetClientRect(&clientRect);

    if (backBuffer_.m_hBitmap) {
        backBufferDc_.SelectBitmap(oldSelectedBm_);
        backBuffer_.DeleteObject();
    }

    backBuffer_.CreateCompatibleBitmap(dc, clientRect.Width(), clientRect.Height());
    oldSelectedBm_ = backBufferDc_.SelectBitmap(backBuffer_);
    return 1;
}

void Toolbar::setDPI(int newDpiX, int newDpiY) {
    if (newDpiX && newDpiY) {
        dpiX_ = newDpiX;
        dpiY_ = newDpiY;
        dpiScaleX_ = newDpiX / 96.0f;
        dpiScaleY_ = newDpiY / 96.0f;
        iconSizeX_ = static_cast<int>(kIconSize * dpiScaleX_);
        iconSizeY_ = static_cast<int>(kIconSize * dpiScaleY_);
        systemFont_ = GuiTools::GetSystemDialogFont(newDpiX);
        CClientDC dc(m_hWnd);
        font_ = std::make_unique<Gdiplus::Font>(dc, systemFont_);
        itemMargin_ = static_cast<int>(kItemMargin * dpiScaleX_);
        itemHorPadding_ = orientation_ == orHorizontal ? static_cast<int>(kItemHorPadding * dpiScaleX_) : static_cast<int>(kVertItemHorPadding * dpiScaleX_);
        //vertItemHorPadding_ = static_cast<int>(kVertItemHorPadding * dpiScaleX_);
        itemVertPadding_ = static_cast<int>(kItemVertPadding * dpiScaleY_);

        dropDownIcon_ = GuiTools::CreateDropDownArrowBitmap(m_hWnd, kDropdownIconSize * dpiScaleX_, kDropdownIconSize * dpiScaleY_);
        tinyDropDownIcon_ = GuiTools::CreateDropDownArrowBitmap(m_hWnd, kTinyDropdownIconSize * dpiScaleX_, kTinyDropdownIconSize * dpiScaleY_);

    }
}

void Toolbar::drawItem(int itemIndex, Gdiplus::Graphics* gr, int x, int y)
{
    using namespace Gdiplus;
    SIZE size = CalcItemSize(gr, itemIndex, x, y, true);

    Item& item = buttons_[itemIndex];

    if ( item.itemDelegate ) {
        item.itemDelegate->DrawItem(item, gr, x, y, dpiScaleX_, dpiScaleY_);
        return;
    }

    RectF bounds(static_cast<Gdiplus::REAL>(x), static_cast<Gdiplus::REAL>(y), float(size.cx), float(size.cy));
    item.rect.left = x;
    item.rect.top = y;
    item.rect.right = size.cx + x;
    item.rect.bottom = size.cy + y;

    SolidBrush brush(item.enabled ? Color(0, 0, 0) : Color(120, 120, 120));

    if (item.state == isHover || item.state == isDown || item.state == isDropDown || item.isChecked) {
        Pen p(Color(198, 196, 197));
        Color gradientColor1 = item.isChecked ? Color(210, 210, 210) : Color(230, 230, 230);
        Color gradientColor2 = item.isChecked ? Color(190, 190, 190) : Color(225, 225, 225);
        LinearGradientBrush br(RectF(float(x)+1, float(y), float(x + size.cx),
                                     float(y + size.cy)+2), gradientColor1, gradientColor2,
                               LinearGradientModeVertical);
        br.SetWrapMode(WrapModeTileFlipX);

        CRoundRect roundRect;
        roundRect.FillRoundRect(gr, &br, Rect(x, y, size.cx, size.cy),
                                Color(BUTTON_BORDER_GRAY, BUTTON_BORDER_GRAY, BUTTON_BORDER_GRAY), BUTTON_RADIUS);

        if (item.type == itComboButton) {
            gr->DrawLine(&p, bounds.X + bounds.Width - kDropdownIconSize * dpiScaleX_ - 2 * dpiScaleX_, bounds.Y + 1,
                         bounds.X + bounds.Width - kDropdownIconSize * dpiScaleX_ - 2 * dpiScaleX_,
                         bounds.Y + bounds.Height - 1);
        }
    }

    REAL iconX = itemHorPadding_ + bounds.X + (item.state == isDown ? 1.0f : 0.f);

    if ( item.type == itComboButton ) {
        gr->DrawImage(dropDownIcon_.get(), bounds.GetRight() - kDropdownIconSize * dpiScaleX_ + (item.state == isDropDown ? 1 : 0), bounds.Y + (bounds.Height - kDropdownIconSize * dpiScaleY_) / 2 + (item.state == isDropDown ? 1 : 0) /* kDropdownIconSize * dpiScaleX_, kDropdownIconSize * dpiScaleY_*/);
    } else if ( item.type == itTinyCombo ) {
        int offsetX = 0;
        if (item.state == isDown) {
            offsetX = -1;
        } else if (item.state == isDropDown) {
            offsetX = 1;
        }

        gr->DrawImage(tinyDropDownIcon_.get(), iconX + iconSizeX_ - 1 + offsetX, bounds.Y + bounds.Height - kTinyDropdownIconSize * dpiScaleY_ + (item.state == isDropDown ? 1 : 0) /*, kTinyDropdownIconSize * dpiScaleX_, kTinyDropdownIconSize * dpiScaleY_*/);
    }

    if (item.icon) {
        Gdiplus::ImageAttributes imageAttr;
    
        // Create ColorMatrix for desaturation and transparency reduction
        Gdiplus::ColorMatrix colorMatrix = {
            0.3f, 0.3f, 0.3f, 0.0f, 0.0f, // Red
            0.3f, 0.3f, 0.3f, 0.0f, 0.0f, // Green
            0.3f, 0.3f, 0.3f, 0.0f, 0.0f, // Blue
            0.0f, 0.0f, 0.0f, 0.8f, 0.0f, // Alpha (50% opacity)
            0.0f, 0.0f, 0.0f, 0.0f, 1.0f  // Translation
        };

        imageAttr.SetColorMatrix(&colorMatrix, Gdiplus::ColorMatrixFlagsDefault, Gdiplus::ColorAdjustTypeBitmap);

        int x = static_cast<int>(iconX);
        int y = static_cast<int>(bounds.Y + (item.state == isDown ? 1 : 0) + (bounds.Height - iconSizeY_) / 2);

        if (item.enabled) {
            gr->DrawImage(item.icon.get(), x, y, iconSizeX_, iconSizeY_);
        } else {
            gr->DrawImage(item.icon.get(), Gdiplus::Rect(x, y, iconSizeX_, iconSizeY_),
                0, 0, item.icon->GetWidth(), item.icon->GetHeight(), Gdiplus::UnitPixel, &imageAttr
            );
        }
    }

    if (showButtonText_) {
        StringFormat format;
        format.SetAlignment(StringAlignmentCenter);
        format.SetLineAlignment(StringAlignmentCenter);
        int iconWidth = (item.icon ? iconSizeX_/*+ itemHorPadding_*/ : 0);
        int textOffsetX = iconWidth + itemHorPadding_;
        RectF textBounds(textOffsetX + bounds.X + (item.state == isDown ? 1 : 0), bounds.Y + (item.state == isDown ? 1 : 0), bounds.Width - textOffsetX - (item.type == itComboButton ? 16 * dpiScaleX_ : 0), bounds.Height);
        if (orientation_ == orVertical) {
            //LOG(INFO) << "textBounds x="<<textBounds.X << " y = " << textBounds.Y << "   "<<item.title;
        }

        gr->DrawString(item.title, -1, font_.get(), textBounds, &format, &brush);
    }
}

void Toolbar::CreateToolTipForItem(size_t index)
{
    Item& item = buttons_[index];

    std::vector<std::pair<RECT, CString>> hints;

    if (!item.hint.IsEmpty()) {
        hints.emplace_back(item.rect, item.hint);
    } else if (item.itemDelegate) {
        hints = item.itemDelegate->getSubItemsHints();
    } else {
        return;
    }

    
    for (const auto& hint : hints) {
        TOOLINFO ti = {};
        ti.cbSize = sizeof(TOOLINFO);
        ti.uFlags = TTF_SUBCLASS;
        ti.hwnd = m_hWnd;
        ti.hinst = _Module.GetModuleInstance();
        //CString textBuffer = item.hint;
        auto textBuffer = std::make_unique<TCHAR[]>(hint.second.GetLength() + 1);
        StringCchCopy(textBuffer.get(), hint.second.GetLength() + 1, hint.second);
        ti.lpszText = textBuffer.get();
        ti.rect = hint.first;
        ti.uId = static_cast<UINT_PTR>(index);
        tooltip_.AddTool(&ti);
    }
}

void Toolbar::updateTooltipForItem(size_t index) {
    Item& item = buttons_[index];

    tooltip_.UpdateTipText(item.hint.GetString(), m_hWnd, static_cast<UINT_PTR>(index));
}

LRESULT Toolbar::OnClose(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/) {
    return 0;
}

bool Toolbar::isPointInComboButtonDropdownArea(int x, int y, const Item& item) {
    return x > static_cast<int>(item.rect.right - dropDownIcon_->GetWidth() - itemMargin_);
}


bool Toolbar::isPointInTinyComboButtonDropdownArea(int x, int y, const Item& item) {
    return x > item.rect.right - 6 * dpiScaleX_ - itemMargin_ && y > item.rect.bottom - 6 * dpiScaleY_ - itemMargin_;
}

LRESULT Toolbar::OnDrawItem(UINT, WPARAM id, LPARAM lParam, BOOL& handled) {
    if (id != ID_TOGGLE_OPTIONS) {
        handled = FALSE;
        return 0;
    }
    auto item = *reinterpret_cast<const DRAWITEMSTRUCT*>(lParam);
    const CRect rect(item.rcItem);
    if (rect.IsRectEmpty())
        return TRUE;
    CMemoryDC dc(item.hDC, rect);
    // Continue the toolbar gradient around the rounded corners.
    dc.BitBlt(0, 0, rect.Width(), rect.Height(), backBufferDc_, itemMargin_, itemMargin_, SRCCOPY);
    item.hDC = dc;
    toggle_.draw(item);
    return TRUE;
}

void OptionsButton::draw(const DRAWITEMSTRUCT& item) {
    using namespace Gdiplus;
    const CRect rect(item.rcItem);
    const bool disabled = (item.itemState & ODS_DISABLED) != 0;
    const bool down = !disabled && (item.itemState & ODS_SELECTED);
    const bool hot = !disabled && (hovered_ || (item.itemState & ODS_FOCUS));
    const BYTE gray = down ? 207 : hot ? 228 : 244;
    SolidBrush fill(Color(gray, gray, gray));
    Graphics gr(item.hDC);
    gr.SetSmoothingMode(SmoothingModeAntiAlias);
    CRoundRect roundRect;
    roundRect.FillRoundRect(&gr, &fill, Rect(0, 0, rect.Width(), rect.Height()),
                            Color(BUTTON_BORDER_GRAY, BUTTON_BORDER_GRAY, BUTTON_BORDER_GRAY), BUTTON_RADIUS);
    const float scale = DPIHelper::GetDpiForWindow(m_hWnd) / 96.0f;
    Color accent;
    accent.SetFromCOLORREF(disabled ? ::GetSysColor(COLOR_GRAYTEXT) : Toolbar::BORDER_COLOR);
    // Show the target layout, leaving room for the button border at every DPI.
    gr.SetSmoothingMode(SmoothingModeNone);
    gr.TranslateTransform(rect.Width() / 2.f, rect.Height() / 2.f + (down ? scale : 0));
    gr.ScaleTransform(scale, scale);
    Pen outline(accent);
    SolidBrush ink(accent);
    if (action_ == OptionsAction::HIDE && item.CtlID != Toolbar::ID_TOGGLE_OPTIONS) {
        outline.SetWidth(1.5f);
        gr.SetSmoothingMode(SmoothingModeAntiAlias);
        gr.DrawLine(&outline, -4, -4, 4, 4);
        gr.DrawLine(&outline, 4, -4, -4, 4);
    } else if (action_ != OptionsAction::UNDOCK && action_ != OptionsAction::SHOW_FLOATING) {
        gr.DrawRectangle(&outline, -7, -5, 14, 10);
        if (action_ != OptionsAction::HIDE)
            gr.FillRectangle(&ink, -6, -4, 3, 9);
    } else {
        gr.DrawRectangle(&outline, -7, -5, 11, 7);
        gr.FillRectangle(&fill, -4, -2, 11, 7);
        gr.DrawRectangle(&outline, -4, -2, 11, 7);
        gr.FillRectangle(&ink, -4, -2, 11, 2);
    }
}

LRESULT Toolbar::OnDPICHanged(UINT /*uMsg*/, WPARAM wParam, LPARAM /*lParam*/, BOOL& /*bHandled*/) {
    int dpiX = LOWORD(wParam);
    int dpiY = HIWORD(wParam);
    setDPI(dpiX, dpiY);
    AutoSize();
    update();
    return 0;
}

LRESULT Toolbar::OnSettingChange(UINT, WPARAM, LPARAM, BOOL& bHandled) {
    updateTextRenderingHint();
    Invalidate();
    bHandled = FALSE;
    return 0;
}

void Toolbar::updateTextRenderingHint() {
    BOOL fontSmoothingEnabled = FALSE;
    if (!SystemParametersInfo(SPI_GETFONTSMOOTHING, 0, &fontSmoothingEnabled, 0) || !fontSmoothingEnabled) {
        textRenderingHint_ = Gdiplus::TextRenderingHintSingleBitPerPixelGridFit;
        return;
    }

    UINT fontSmoothingType = FE_FONTSMOOTHINGSTANDARD;
    if (SystemParametersInfo(SPI_GETFONTSMOOTHINGTYPE, 0, &fontSmoothingType, 0)
        && fontSmoothingType == FE_FONTSMOOTHINGCLEARTYPE) {
        textRenderingHint_ = Gdiplus::TextRenderingHintClearTypeGridFit;
    } else {
        textRenderingHint_ = Gdiplus::TextRenderingHintAntiAliasGridFit;
    }
}

void Toolbar::setMovable(bool value) {
    movable_ = value;
}

void Toolbar::setShowButtonText(bool show) {
    showButtonText_ = show;
}

void Toolbar::enableButton(int index, bool enable) {
    if (index < 0 || index >= buttons_.size()) {
        return;
    }
    auto& button = buttons_[index];
    button.enabled = enable;
    InvalidateRect(&button.rect, FALSE);
}

Toolbar::Orientation Toolbar::orientation() const {
    return orientation_;
}

void Toolbar::setMoveParent(bool move) {
    moveParent_ = move;
}


void Toolbar::update() {
    AutoSize();
    Invalidate();
}

}
