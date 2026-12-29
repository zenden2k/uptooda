#include "OptionsPanel.h"

#include <VersionHelpers.h>
#include <algorithm>
#include <cmath>
#include <vsstyle.h>

#include "3rdpart/ColorButton.h"
#include "Core/Images/Utils.h"
#include "Core/i18n/Translator.h"
#include "CustomTrackBarControl.h"
#include "Gui/GuiTools.h"
#include "Gui/Helpers/DPIHelper.h"
#include "ImageEditor/Canvas.h"
#include "ImageEditor/MovableElements.h"
#include "OptionsPanelPlacement.h"
#include "Toolbar.h"

namespace ImageEditor {
namespace {
constexpr int WIDTH = 348;
constexpr int FRAME_INSET = (Toolbar::CORNER_DIAMETER + 1) / 2;
constexpr int ROW = 32;
constexpr int MARGIN = 9;
constexpr DWORD CONTROL = WS_VISIBLE | WS_CHILD | WS_TABSTOP;

CString Label(OptionId id) {
    using enum OptionId;
    switch (id) {
    case FOREGROUND:
        return TR("Foreground color");
    case BACKGROUND:
        return TR("Background color");
    case PEN_SIZE:
        return TR("Line thickness");
    case ROUNDING:
        return TR("Rounding radius");
    case BLUR:
        return TR("Blur radius");
    case INVERT:
        return TR("Invert selection");
    case BORDER:
        return TR("Draw border");
    case ARROW:
        return TR("Type of arrow");
    case SHAPE:
        return TR("Shape");
    case FONT:
        return TR("Font");
    case TEXT_COLOR:
        return TR("Text color");
    case ALIGNMENT:
        return TR("Alignment");
    case FILL:
        return TR("Fill background");
    case SHADOW:
        return TR("Shadow");
    case STEP_SIZE:
        return TR("Font size:");
    case FIRST_NUMBER:
        return TR("Initial value:");
    }
    return { };
}

class OptionControl {
public:
    OptionControl(Canvas& canvas, const AbstractOption& option) : canvas_(canvas), id_(option.Id) {
    }
    virtual ~OptionControl() = default;
    virtual void create(HWND page, UINT controlId, const AbstractOption& option) = 0;
    virtual void refresh(const OptionValue& value) = 0;
    virtual void command(WORD) {
    }
    virtual void scroll(WORD) {
    }
    virtual void position(CRect rect, int dpi) {
        control_.MoveWindow(rect);
    }

    void init(HWND page, UINT controlId, const AbstractOption& option) {
        if (option.kind() != OptionKind::CHECK) {
            const bool textBorder
                = id_ == OptionId::PEN_SIZE && canvas_.activeOptions().type() == DrawingToolType::dtText;
            label_.Create(page, CWindow::rcDefault, textBorder ? TR("Border thickness") : Label(id_),
                          WS_CHILD | WS_VISIBLE | SS_CENTERIMAGE | SS_ENDELLIPSIS);
        }
        create(page, controlId, option);
    }

    void layout(int y, int dpi) {
        CRect rect(MARGIN, y, WIDTH - MARGIN, y + 24);
        if (label_.IsWindow()) {
            CRect label(rect);
            label.right = 129;
            label_.MoveWindow(label.MulDiv(dpi, 96));
            rect.left = 134;
        }
        position(rect.MulDiv(dpi, 96), dpi);
    }
    void update(const OptionList& options) {
        refresh(options.find(id_)->value());
    }

protected:
    Canvas& canvas_;
    OptionId id_;
    CStatic label_;
    CWindow control_;
};

class CheckControl final : public OptionControl {
public:
    using OptionControl::OptionControl;
    void create(HWND page, UINT controlId, const AbstractOption&) override {
        control_ = button_.Create(page, CWindow::rcDefault, Label(id_), CONTROL | BS_AUTOCHECKBOX, 0, controlId);
    }
    void refresh(const OptionValue& value) override {
        button_.SetCheck(std::get<bool>(value) ? BST_CHECKED : BST_UNCHECKED);
    }
    void command(WORD code) override {
        if (code == BN_CLICKED)
            canvas_.changeOption(id_, button_.GetCheck() == BST_CHECKED);
    }

private:
    CButton button_;
};

class ArrowComboBox : public CWindowImpl<ArrowComboBox, CComboBox> {
public:
    BEGIN_MSG_MAP(ArrowComboBox)
    MESSAGE_HANDLER(OCM_DRAWITEM, onDrawItem)
    END_MSG_MAP()

private:
    LRESULT onDrawItem(UINT, WPARAM, LPARAM lParam, BOOL&) {
        const auto& item = *reinterpret_cast<const DRAWITEMSTRUCT*>(lParam);
        const bool highlighted
            = !(item.itemState & ODS_COMBOBOXEDIT) && (item.itemState & (ODS_SELECTED | ODS_HOTLIGHT));
        const CRect rect(item.rcItem);
        ::FillRect(item.hDC, &rect, ::GetSysColorBrush(highlighted ? COLOR_HIGHLIGHT : COLOR_WINDOW));
        if (item.itemID != static_cast<UINT>(-1)) {
            Gdiplus::Color color;
            color.SetFromCOLORREF(::GetSysColor(highlighted ? COLOR_HIGHLIGHTTEXT : COLOR_WINDOWTEXT));
            Gdiplus::Graphics graphics(item.hDC);
            graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
            const int thickness = std::max(1, rect.Height() / 6);
            const int inset = rect.Height() / 2;
            const int y = rect.CenterPoint().y;
            Arrow::render(&graphics, color, thickness, { rect.left + inset, y }, { rect.right - inset, y },
                          static_cast<Arrow::ArrowMode>(item.itemID));
        }
        if ((item.itemState & ODS_FOCUS) && !(item.itemState & ODS_NOFOCUSRECT))
            ::DrawFocusRect(item.hDC, &rect);
        return TRUE;
    }
};

class ChoiceControl final : public OptionControl {
public:
    using OptionControl::OptionControl;
    void create(HWND page, UINT controlId, const AbstractOption& option) override {
        DWORD style = CONTROL | CBS_DROPDOWNLIST;
        if (id_ == OptionId::ARROW)
            style |= CBS_OWNERDRAWFIXED | CBS_HASSTRINGS;
        control_ = combo_.Create(page, CWindow::rcDefault, nullptr, style, 0, controlId);
        first_ = option.Minimum;
        if (id_ == OptionId::SHAPE) {
            combo_.AddString(TR("Ellipse"));
            combo_.AddString(TR("Rounded rectangle"));
        } else if (id_ == OptionId::ALIGNMENT) {
            combo_.AddString(TR("Left"));
            combo_.AddString(TR("Right"));
            combo_.AddString(TR("Center"));
        } else if (id_ == OptionId::ARROW) {
            arrowCombo_.SubclassWindow(control_);
            combo_.AddString(TR("Filled arrow"));
            combo_.AddString(TR("Open arrow"));
        }
    }
    void position(CRect rect, int dpi) override {
        if (id_ == OptionId::ARROW) {
            const int height = MulDiv(18, dpi, 96);
            combo_.SetItemHeight(0, height);
            combo_.SetItemHeight(-1, height);
        }
        rect.bottom += MulDiv(100, dpi, 96);
        combo_.MoveWindow(rect);
    }
    void refresh(const OptionValue& value) override {
        const int index = std::get<int>(value) - first_;
        if (combo_.GetCurSel() != index)
            combo_.SetCurSel(index);
    }
    void command(WORD code) override {
        if (code == CBN_SELCHANGE)
            canvas_.changeOption(id_, first_ + combo_.GetCurSel());
    }

private:
    CComboBox combo_;
    ArrowComboBox arrowCombo_;
    int first_ = 0;
};

class NumberEdit : public CWindowImpl<NumberEdit, CEdit> {
public:
    BEGIN_MSG_MAP(NumberEdit)
    MESSAGE_HANDLER(WM_NCPAINT, onPaintBorder)
    MESSAGE_HANDLER(WM_MOUSEMOVE, onMouse)
    MESSAGE_HANDLER(WM_MOUSELEAVE, onMouse)
    MESSAGE_HANDLER(WM_SETFOCUS, onFocus)
    MESSAGE_HANDLER(WM_KILLFOCUS, onFocus)
    END_MSG_MAP()

private:
    bool hot_ = false;

    LRESULT onPaintBorder(UINT, WPARAM wParam, LPARAM, BOOL& handled) {
        handled = FALSE;
        if (HTHEME theme = ::OpenThemeData(m_hWnd, L"EDIT")) {
            int state = hot_ ? EPSN_HOT : EPSN_NORMAL;
            if (!IsWindowEnabled())
                state = EPSN_DISABLED;
            else if (::GetFocus() == m_hWnd)
                state = EPSN_FOCUSED;
            const auto region = wParam == 1 ? nullptr : reinterpret_cast<HRGN>(wParam);
            handled = AtlDrawThemeClientEdge(theme, m_hWnd, region, ::GetSysColorBrush(COLOR_WINDOW),
                                             EP_EDITBORDER_NOSCROLL, state);
            ::CloseThemeData(theme);
        }
        return 0;
    }

    LRESULT onMouse(UINT message, WPARAM, LPARAM, BOOL& handled) {
        handled = FALSE;
        const bool hot = message == WM_MOUSEMOVE;
        if (hot != hot_) {
            hot_ = hot;
            if (hot_) {
                TRACKMOUSEEVENT event { sizeof(event), TME_LEAVE, m_hWnd, 0 };
                ::TrackMouseEvent(&event);
            }
            RedrawWindow(nullptr, nullptr, RDW_INVALIDATE | RDW_FRAME);
        }
        return 0;
    }

    LRESULT onFocus(UINT, WPARAM, LPARAM, BOOL& handled) {
        handled = FALSE;
        RedrawWindow(nullptr, nullptr, RDW_INVALIDATE | RDW_FRAME);
        return 0;
    }
};

class NumberControl final : public OptionControl {
public:
    using OptionControl::OptionControl;
    void create(HWND page, UINT controlId, const AbstractOption& option) override {
        CEdit edit;
        control_ = edit.Create(page, CWindow::rcDefault, nullptr,
                               CONTROL | WS_CLIPCHILDREN | ES_NUMBER | ES_AUTOHSCROLL, WS_EX_CLIENTEDGE, controlId);
        edit_.SubclassWindow(control_);
        edit_.SetLimitText(6);
        spin_.Create(edit_, CWindow::rcDefault, nullptr,
                     WS_CHILD | WS_VISIBLE | UDS_SETBUDDYINT | UDS_ARROWKEYS | UDS_NOTHOUSANDS);
        spin_.SetRange32(option.Minimum, option.Maximum);
        spin_.SetBuddy(edit_);
    }
    void position(CRect rect, int dpi) override {
        const int width = DPIHelper::GetSystemMetricsForDpi(SM_CXVSCROLL, dpi);
        edit_.MoveWindow(rect);
        CRect client;
        edit_.GetClientRect(client);
        edit_.SetMargins(0, width + MulDiv(2, dpi, 96), EC_RIGHTMARGIN);
        spin_.MoveWindow(client.right - width, client.top, width, client.Height());
    }
    void refresh(const OptionValue& value) override {
        const int v = std::get<int>(value);
        BOOL error = FALSE;
        const int displayed = spin_.GetPos32(&error);
        if (error || displayed != v)
            spin_.SetPos32(v);
    }
    void command(WORD code) override {
        if (code == EN_CHANGE) {
            BOOL error = FALSE;
            const int v = spin_.GetPos32(&error);
            if (!error)
                canvas_.changeOption(id_, v);
        } else if (code == EN_KILLFOCUS) {
            if (const auto* option = canvas_.activeOptions().find(id_))
                refresh(option->value());
        }
    }

private:
    NumberEdit edit_;
    CUpDownCtrl spin_;
};

class SliderControl final : public OptionControl {
public:
    using OptionControl::OptionControl;
    void create(HWND page, UINT controlId, const AbstractOption& option) override {
        scale_ = option.Scale;
        control_ = slider_.Create(page, CWindow::rcDefault, nullptr, CONTROL | TBS_HORZ | TBS_NOTICKS, 0, controlId);
        slider_.SetRange(option.Minimum * scale_, option.Maximum * scale_);
        value_.Create(page, CWindow::rcDefault, nullptr, WS_CHILD | WS_VISIBLE | SS_CENTERIMAGE | SS_RIGHT);
    }
    void position(CRect rect, int dpi) override {
        CRect value(rect);
        rect.right -= MulDiv(60, dpi, 96);
        value.left = rect.right;
        value_.MoveWindow(value);
        slider_.MoveWindow(rect);
    }
    void refresh(const OptionValue& value) override {
        CString label;
        int pos;
        if (scale_ == 1) {
            pos = std::get<int>(value);
            label.Format(L"%d px", pos);
        } else {
            float radius = std::get<float>(value);
            pos = static_cast<int>(std::round(radius * scale_));
            label.Format(L"%.2f", radius);
        }
        if (slider_.GetPos() != pos)
            slider_.SetPos(pos);
        value_.SetWindowText(label);
    }
    void scroll(WORD code) override {
        if (code == TB_ENDTRACK) {
            canvas_.endOptionEdit();
            return;
        }
        canvas_.beginOptionEdit();
        if (scale_ == 1)
            canvas_.changeOption(id_, slider_.GetPos());
        else
            canvas_.changeOption(id_, static_cast<float>(slider_.GetPos()) / scale_);
        if (code == TB_THUMBPOSITION)
            canvas_.endOptionEdit();
    }

private:
    CCustomTrackBarControl slider_;
    CStatic value_;
    int scale_ = 1;
};

class ColorControl final : public OptionControl {
public:
    using OptionControl::OptionControl;
    void create(HWND page, UINT controlId, const AbstractOption&) override {
        CButton button;
        control_ = button.Create(page, CWindow::rcDefault, nullptr, CONTROL | BS_PUSHBUTTON, 0, controlId);
        color_.SubclassWindow(control_);
        color_.SetCustomText(TR("More colors..."));
        color_.SetColorCodeText(TR("Get color code..."));
        color_.setOnSelChangeCallback([this](COLORREF color, BOOL valid) {
            if (valid)
                canvas_.changeOption(id_, Gdiplus::Color(GetRValue(color), GetGValue(color), GetBValue(color)));
        });
    }
    void refresh(const OptionValue& value) override {
        const COLORREF color = std::get<Gdiplus::Color>(value).ToCOLORREF();
        if (color_.GetColor() != color)
            color_.SetColor(color);
    }

private:
    CColorButton color_;
};

class FontControl final : public OptionControl {
public:
    using OptionControl::OptionControl;
    void create(HWND page, UINT controlId, const AbstractOption&) override {
        CButton button;
        control_ = button.Create(page, CWindow::rcDefault, nullptr, CONTROL | BS_PUSHBUTTON, 0, controlId);
    }
    void refresh(const OptionValue& value) override {
        font_ = std::get<LOGFONT>(value);
        CString label;
        label.Format(L"%s, %d", font_.lfFaceName, MulDiv(-font_.lfHeight, 72, DPIHelper::GetDpiForWindow(control_)));
        control_.SetWindowText(label);
    }
    void command(WORD code) override {
        if (code != BN_CLICKED)
            return;
        LOGFONT font = font_;
        CHOOSEFONT dialog { sizeof(CHOOSEFONT) };
        dialog.hwndOwner = ::GetAncestor(control_, GA_ROOTOWNER);
        dialog.lpLogFont = &font;
        dialog.Flags = CF_SCREENFONTS | CF_INITTOLOGFONTSTRUCT | CF_FORCEFONTEXIST | CF_ENABLEHOOK;
        dialog.lpfnHook = centerFontDialog;
        dialog.lCustData = reinterpret_cast<LPARAM>(::MonitorFromWindow(control_, MONITOR_DEFAULTTONEAREST));
        if (::ChooseFont(&dialog))
            canvas_.changeOption(id_, font);
    }

private:
    static UINT_PTR CALLBACK centerFontDialog(HWND window, UINT message, WPARAM, LPARAM lParam) {
        if (message != WM_INITDIALOG)
            return 0;

        const auto* dialog = reinterpret_cast<const CHOOSEFONT*>(lParam);
        MONITORINFO monitor { sizeof(MONITORINFO) };
        if (!::GetMonitorInfo(reinterpret_cast<HMONITOR>(dialog->lCustData), &monitor))
            return 0;

        const CRect workArea(monitor.rcWork);
        // Moving to a monitor with a different DPI can resize the dialog.
        for (int attempt = 0; attempt < 2; ++attempt) {
            CRect bounds;
            if (!::GetWindowRect(window, &bounds))
                break;
            const int x = workArea.left + std::max(0, (workArea.Width() - bounds.Width()) / 2);
            const int y = workArea.top + std::max(0, (workArea.Height() - bounds.Height()) / 2);
            if (bounds.left == x && bounds.top == y)
                break;
            ::SetWindowPos(window, nullptr, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        }
        return 0;
    }

    LOGFONT font_ { };
};

class OptionControlFactory {
public:
    static std::unique_ptr<OptionControl> create(Canvas& canvas, const AbstractOption& option) {
        switch (option.kind()) {
        case OptionKind::CHECK:
            return std::make_unique<CheckControl>(canvas, option);
        case OptionKind::CHOICE:
            return std::make_unique<ChoiceControl>(canvas, option);
        case OptionKind::NUMBER:
            return std::make_unique<NumberControl>(canvas, option);
        case OptionKind::SLIDER:
            return std::make_unique<SliderControl>(canvas, option);
        case OptionKind::COLOR:
            return std::make_unique<ColorControl>(canvas, option);
        case OptionKind::FONT:
            return std::make_unique<FontControl>(canvas, option);
        }
        throw std::logic_error("Unsupported image editor option");
    }
};
}

class OptionsPage : public CWindowImpl<OptionsPage> {
public:
    DECLARE_WND_CLASS_EX(L"ImageEditor_OptionsPage", 0, COLOR_BTNFACE)
    BEGIN_MSG_MAP(OptionsPage)
    MESSAGE_HANDLER(WM_COMMAND, onCommand)
    MESSAGE_HANDLER(WM_HSCROLL, onScroll)
    MESSAGE_HANDLER(WM_CTLCOLORSTATIC, onControlColor)
    MESSAGE_HANDLER(WM_CTLCOLORBTN, onControlColor)
    MESSAGE_HANDLER(WM_CTLCOLORLISTBOX, onControlColor)
    REFLECT_NOTIFICATIONS()
    END_MSG_MAP()

    OptionsPage(HWND parent, HWND editor, Canvas& canvas, const OptionList& options) : editor_(editor) {
        Create(parent, CWindow::rcDefault, nullptr, WS_CHILD | WS_CLIPCHILDREN, WS_EX_CONTROLPARENT);
        if (options.type() == DrawingToolType::dtCrop) {
            apply_.Create(m_hWnd, CWindow::rcDefault, TR("Apply crop"), CONTROL | BS_PUSHBUTTON, 0, APPLY);
            cancel_.Create(m_hWnd, CWindow::rcDefault, TR("Cancel"), CONTROL | BS_PUSHBUTTON, 0, CANCEL);
        }
        for (const auto& option : options.items()) {
            if (option->Id == OptionId::SHADOW && canvas.shadowsDisabled())
                continue;
            auto control = OptionControlFactory::create(canvas, *option);
            control->init(m_hWnd, FIRST + static_cast<UINT>(controls_.size()), *option);
            controls_.push_back(std::move(control));
        }
    }

    void refresh(const Canvas& canvas) {
        const auto& options = canvas.activeOptions();
        updating_ = true;
        for (auto& control : controls_)
            control->update(options);
        updating_ = false;
    }

    CSize layout(int dpi, int top) {
        const int count = std::max(1, static_cast<int>(controls_.size()));
        CSize size(MulDiv(WIDTH, dpi, 96), MulDiv(MARGIN * 2 + ROW * count - 8, dpi, 96));
        if (dpi_ != dpi || top_ != top) {
            top_ = top;
            MoveWindow(0, top, size.cx, size.cy);
        }
        size.cy += top;
        if (dpi_ == dpi)
            return size;
        dpi_ = dpi;
        updating_ = true;
        CFont font;
        font.Attach(GuiTools::GetSystemDialogFont(dpi));
        for (HWND child = ::GetWindow(m_hWnd, GW_CHILD); child; child = ::GetWindow(child, GW_HWNDNEXT)) {
            ::SendMessage(child, WM_SETFONT, reinterpret_cast<WPARAM>(font.m_hFont), TRUE);
        }
        if (font_.m_hFont)
            font_.DeleteObject();
        font_.Attach(font.Detach());
        int y = MARGIN;
        for (auto& control : controls_) {
            control->layout(y, dpi);
            y += ROW;
        }
        if (apply_.IsWindow()) {
            apply_.MoveWindow(CRect(MARGIN, MARGIN, WIDTH / 2 - 3, MARGIN + 24).MulDiv(dpi, 96));
            cancel_.MoveWindow(CRect(WIDTH / 2 + 3, MARGIN, WIDTH - MARGIN, MARGIN + 24).MulDiv(dpi, 96));
        }
        updating_ = false;
        return size;
    }

private:
    enum { APPLY = 150, CANCEL, FIRST = 200 };
    HWND editor_;
    std::vector<std::unique_ptr<OptionControl>> controls_;
    CButton apply_, cancel_;
    CFont font_;
    bool updating_ = true;
    int dpi_ = 0;
    int top_ = 0;

    LRESULT onControlColor(UINT, WPARAM wParam, LPARAM, BOOL&) {
        // Trackbars also request their background via WM_CTLCOLORSTATIC.
        ::SetBkColor(reinterpret_cast<HDC>(wParam), ::GetSysColor(COLOR_BTNFACE));
        return reinterpret_cast<LRESULT>(::GetSysColorBrush(COLOR_BTNFACE));
    }

    LRESULT onCommand(UINT, WPARAM wParam, LPARAM, BOOL& handled) {
        const auto id = LOWORD(wParam);
        if (updating_)
            return 0;
        if (id == APPLY || id == CANCEL) {
            ::SendMessage(editor_, id == APPLY ? MTBM_APPLY : MTBM_CANCEL, 0, 0);
            return 0;
        }
        if (id >= FIRST && id - FIRST < controls_.size())
            controls_[id - FIRST]->command(HIWORD(wParam));
        handled = FALSE;
        return 0;
    }

    LRESULT onScroll(UINT, WPARAM wParam, LPARAM lParam, BOOL&) {
        const int index = ::GetDlgCtrlID(reinterpret_cast<HWND>(lParam)) - FIRST;
        if (!updating_ && index >= 0 && index < controls_.size())
            controls_[index]->scroll(LOWORD(wParam));
        return 0;
    }
};

// Keep native controls in a normal window. Only the frame behind them needs per-pixel alpha.
class OptionsFrame : public CWindowImpl<OptionsFrame> {
public:
    DECLARE_WND_CLASS_EX(L"ImageEditor_OptionsFrame", 0, COLOR_BTNFACE)
    BEGIN_MSG_MAP(OptionsFrame)
    MESSAGE_HANDLER(WM_PAINT, onPaint)
    END_MSG_MAP()

    void create(HWND editor, bool child, bool floating) {
        floating_ = floating;
        DWORD exStyle = WS_EX_NOACTIVATE | (child ? 0 : WS_EX_TOOLWINDOW);
        if (IsWindows8OrGreater())
            exStyle |= WS_EX_LAYERED;
        Create(editor, CRect(0, 0, 0, 0), nullptr, (child ? WS_CHILD : WS_POPUP) | WS_CLIPSIBLINGS, exStyle);
    }

    void position(HWND content, const CRect& rect, bool left) {
        const auto color = ::GetSysColor(COLOR_BTNFACE);
        if (size_ != rect.Size() || left_ != left || background_ != color) {
            size_ = rect.Size();
            left_ = left;
            background_ = color;
            if ((GetExStyle() & WS_EX_LAYERED) && !updateLayer()) {
                ModifyStyleEx(WS_EX_LAYERED, 0);
            }
            Invalidate();
        }
        SetWindowPos(content, rect, SWP_NOACTIVATE | SWP_NOOWNERZORDER | SWP_SHOWWINDOW);
    }

private:
    CSize size_ { 0, 0 };
    bool floating_ = false;
    bool left_ = false;
    COLORREF background_ = CLR_INVALID;

    bool updateLayer() {
        BITMAPINFO info { };
        info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        info.bmiHeader.biWidth = size_.cx;
        info.bmiHeader.biHeight = -size_.cy;
        info.bmiHeader.biPlanes = 1;
        info.bmiHeader.biBitCount = 32;
        void* bits = nullptr;
        CBitmap bitmap;
        bitmap.CreateDIBSection(nullptr, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
        if (!bits)
            return false;
        {
            using namespace Gdiplus;
            Bitmap image(size_.cx, size_.cy, size_.cx * 4, PixelFormat32bppPARGB, static_cast<BYTE*>(bits));
            Graphics graphics(&image);
            graphics.Clear(Color::Transparent);
            graphics.SetSmoothingMode(SmoothingModeAntiAlias);
            Color background, border;
            background.SetFromCOLORREF(background_);
            border.SetFromCOLORREF(Toolbar::BORDER_COLOR);
            SolidBrush fill(background);
            Pen pen(border);
            // Extend the near edge beyond the bitmap so only the toolbar draws the shared border.
            const int diameter = Toolbar::CORNER_DIAMETER;
            const int extension = floating_ ? 0 : diameter;
            Rect outline(left_ ? 0 : -extension, 0, size_.cx + extension - 1, size_.cy - 1);
            ImageUtils::DrawRoundedRectangle(&graphics, outline, diameter, &pen, &fill);
        }
        CDC dc;
        dc.CreateCompatibleDC(nullptr);
        auto previous = dc.SelectBitmap(bitmap);
        POINT origin { };
        BLENDFUNCTION blend { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
        const BOOL ok = ::UpdateLayeredWindow(m_hWnd, nullptr, nullptr, &size_, dc, &origin, 0, &blend, ULW_ALPHA);
        dc.SelectBitmap(previous);
        return ok != FALSE;
    }

    LRESULT onPaint(UINT, WPARAM, LPARAM, BOOL&) {
        CPaintDC dc(m_hWnd);
        if (!(GetExStyle() & WS_EX_LAYERED)) {
            // Keep both panel modes square on Windows 7.
            dc.FillSolidRect(0, 0, size_.cx, 1, Toolbar::BORDER_COLOR);
            dc.FillSolidRect(0, size_.cy - 1, size_.cx, 1, Toolbar::BORDER_COLOR);
            if (floating_)
                dc.FillSolidRect(0, 0, 1, size_.cy, Toolbar::BORDER_COLOR);
            dc.FillSolidRect(left_ ? 0 : size_.cx - 1, 0, 1, size_.cy, Toolbar::BORDER_COLOR);
        }
        return 0;
    }
};

class OptionsHost : public CWindowImpl<OptionsHost> {
public:
    DECLARE_WND_CLASS_EX(L"ImageEditor_Options", 0, COLOR_BTNFACE)
    BEGIN_MSG_MAP(OptionsHost)
    COMMAND_ID_HANDLER(ID_HIDE, onButton)
    COMMAND_ID_HANDLER(ID_DOCK, onButton)
    MESSAGE_HANDLER(WM_NCHITTEST, onHitTest)
    MESSAGE_HANDLER(WM_WINDOWPOSCHANGED, onPositionChanged)
    MESSAGE_HANDLER(WM_DRAWITEM, onDrawItem)
    MESSAGE_HANDLER(WM_CLOSE, onClose)
    MESSAGE_HANDLER(WM_DPICHANGED, onDpiChanged)
    MESSAGE_HANDLER(WM_EXITSIZEMOVE, onMoveFinished)
    END_MSG_MAP()

    OptionsHost(HWND editor, bool child, bool palette) : editor_(editor), floating_(palette) {
        DWORD exStyle = WS_EX_CONTROLPARENT;
        if (!child) {
            exStyle |= WS_EX_TOOLWINDOW;
            if (::GetWindowLong(editor, GWL_EXSTYLE) & WS_EX_TOPMOST)
                exStyle |= WS_EX_TOPMOST;
        }
        frame_.create(editor, child, palette);
        Create(editor, CRect(0, 0, WIDTH, 100), TR("Options"),
               (child ? WS_CHILD : WS_POPUP) | WS_CLIPCHILDREN | WS_CLIPSIBLINGS, exStyle);
        caption_.Create(m_hWnd, rcDefault, TR("Options"), WS_CHILD | WS_VISIBLE | SS_CENTERIMAGE | SS_ENDELLIPSIS);
        dockButton_.create(m_hWnd, ID_DOCK, palette ? OptionsAction::DOCK : OptionsAction::UNDOCK, true);
        hideButton_.create(m_hWnd, ID_HIDE, OptionsAction::HIDE, true);
    }

    CSize layout(OptionsPage& page, int dpi) {
        const int height = MulDiv(OptionsButton::HEIGHT, dpi, 96);
        CSize size = page.layout(dpi, height);
        if (dpi_ != dpi) {
            dpi_ = dpi;
            CFont font;
            font.Attach(GuiTools::GetSystemDialogFont(dpi));
            caption_.SetFont(font);
            if (font_.m_hFont)
                font_.DeleteObject();
            font_.Attach(font.Detach());
            const int margin = MulDiv(MARGIN, dpi, 96);
            const int dockX = size.cx - 2 * height - MulDiv(6, dpi, 96);
            caption_.MoveWindow(margin, 0, dockX - 2 * margin, height);
            dockButton_.SetWindowPos(HWND_BOTTOM, dockX, 0, height, height, SWP_NOACTIVATE);
            hideButton_.SetWindowPos(HWND_BOTTOM, size.cx - height, 0, height, height, SWP_NOACTIVATE);
        }
        size.cx += 2 * FRAME_INSET;
        size.cy += 2 * FRAME_INSET;
        return size;
    }

    void position(HWND insertAfter, CRect bounds, bool left, UINT flags) {
        CRect content(bounds);
        content.DeflateRect(FRAME_INSET, FRAME_INSET);
        SetWindowPos(insertAfter, content, flags);
        if (!floating_)
            frame_.position(m_hWnd, bounds, left);
    }

    void hide() {
        frame_.ShowWindow(SW_HIDE);
        ShowWindow(SW_HIDE);
    }

private:
    HWND editor_;
    bool floating_;
    OptionsFrame frame_;
    static constexpr int ID_HIDE = 12002;
    static constexpr int ID_DOCK = 12003;
    OptionsButton dockButton_;
    OptionsButton hideButton_;
    CStatic caption_;
    CFont font_;
    int dpi_ = 0;

    LRESULT onDrawItem(UINT, WPARAM id, LPARAM lParam, BOOL& handled) {
        if (id != ID_HIDE && id != ID_DOCK) {
            handled = FALSE;
            return 0;
        }
        const auto& item = *reinterpret_cast<DRAWITEMSTRUCT*>(lParam);
        ::FillRect(item.hDC, &item.rcItem, ::GetSysColorBrush(COLOR_BTNFACE));
        (id == ID_HIDE ? hideButton_ : dockButton_).draw(item);
        return TRUE;
    }

    LRESULT onButton(WORD, WORD id, HWND, BOOL&) {
        (id == ID_HIDE ? hideButton_ : dockButton_).invoke(editor_);
        return 0;
    }

    LRESULT onPositionChanged(UINT, WPARAM, LPARAM, BOOL& handled) {
        handled = FALSE;
        // The system moves the floating content directly during a caption drag.
        if (floating_ && (GetStyle() & WS_VISIBLE)) {
            CRect bounds;
            GetWindowRect(bounds);
            bounds.InflateRect(FRAME_INSET, FRAME_INSET);
            frame_.position(m_hWnd, bounds, false);
        }
        return 0;
    }

    LRESULT onHitTest(UINT message, WPARAM wParam, LPARAM lParam, BOOL&) {
        const auto hit = DefWindowProc(message, wParam, lParam);
        if (hit == HTCLIENT && floating_ && dockButton_.IsWindow()) {
            CRect button;
            dockButton_.GetWindowRect(button);
            const CPoint point(lParam);
            if (point.x < button.left && point.y >= button.top && point.y < button.bottom)
                return HTCAPTION;
        }
        return hit;
    }

    LRESULT onClose(UINT, WPARAM, LPARAM, BOOL&) {
        if (IsWindowVisible() && floating_)
            hideButton_.invoke(editor_);
        return 0;
    }
    LRESULT onMoveFinished(UINT, WPARAM, LPARAM, BOOL&) {
        ::PostMessage(editor_, MTBM_TOOLBAR_MOVED, reinterpret_cast<WPARAM>(m_hWnd), 0);
        return 0;
    }
    LRESULT onDpiChanged(UINT, WPARAM, LPARAM lParam, BOOL&) {
        const auto* suggested = reinterpret_cast<RECT*>(lParam);
        SetWindowPos(nullptr, suggested, SWP_NOACTIVATE | SWP_NOZORDER);
        ::PostMessage(editor_, MTBM_TOOLBAR_MOVED, 0, 0);
        return 0;
    }
};

OptionsPanel::OptionsPanel(HWND editor, HWND toolbar, HWND view, Canvas& canvas, bool windowed, OptionsPanelMode mode) :
    editor_(editor), toolbar_(toolbar), view_(view), canvas_(canvas), windowed_(windowed), mode_(mode),
    dock_(std::make_unique<OptionsHost>(editor, windowed, false)),
    palette_(std::make_unique<OptionsHost>(editor, false, true)) {
    hidden_ = mode == OptionsPanelMode::HIDDEN || mode == OptionsPanelMode::HIDDEN_FLOATING;
    if (mode == OptionsPanelMode::HIDDEN_FLOATING)
        mode_ = OptionsPanelMode::FLOATING;
    else if (mode != OptionsPanelMode::FLOATING)
        mode_ = OptionsPanelMode::DOCKED;
}

OptionsPanel::~OptionsPanel() = default;

OptionsHost& OptionsPanel::host() const {
    return temporaryCrop_ || mode_ == OptionsPanelMode::FLOATING ? *palette_ : *dock_;
}

bool OptionsPanel::hasContent() const {
    const auto& options = canvas_.activeOptions();
    if (options.type() == DrawingToolType::dtCrop)
        return windowed_ && canvas_.hasElementOfType(ElementType::etCrop);
    return !options.items().empty();
}

void OptionsPanel::hide() {
    if (active_) {
        host().hide();
        active_->ShowWindow(SW_HIDE);
        active_ = nullptr;
    }
}

void OptionsPanel::refresh(bool drawingFinished) {
    if (canvas_.isDrawing()) {
        obscured_ = false;
        hide();
        return;
    }
    if (!hasContent()) {
        hide();
        temporaryCrop_ = false;
        obscured_ = false;
        return;
    }
    if (obscured_)
        return;
    const auto& options = canvas_.activeOptions();
    const auto type = options.type();
    const bool crop = type == DrawingToolType::dtCrop;
    // Show Apply/Cancel without changing the saved panel mode.
    if (hidden_) {
        if (!crop) {
            hide();
            temporaryCrop_ = false;
            return;
        }
        if (!drawingFinished && !temporaryCrop_)
            return;
        temporaryCrop_ = true;
    }
    auto& page = pages_[type];
    if (!page)
        page = std::make_unique<OptionsPage>(host(), editor_, canvas_, options);
    if (active_ == page.get() && page->GetParent() == host().m_hWnd && (host().GetStyle() & WS_VISIBLE)) {
        page->refresh(canvas_);
        return;
    }
    if (active_ && active_ != page.get())
        active_->ShowWindow(SW_HIDE);
    active_ = page.get();
    if (active_->GetParent() != host().m_hWnd) {
        active_->ShowWindow(SW_HIDE);
        active_->SetParent(host());
    }
    active_->refresh(canvas_);
    if (!position(drawingFinished && !crop ? visibleDrawingRect() : CRect(0, 0, 0, 0))) {
        obscured_ = true;
        hide();
        return;
    }
    active_->ShowWindow(SW_SHOWNOACTIVATE);
    if (!(host().GetStyle() & WS_VISIBLE))
        host().ShowWindow(SW_SHOWNOACTIVATE);
}

std::optional<OptionsAction> OptionsPanel::visibilityAction() const {
    if (!hasContent())
        return std::nullopt;
    if (!obscured_ && (!hidden_ || temporaryCrop_))
        return OptionsAction::HIDE;
    return mode_ == OptionsPanelMode::FLOATING ? OptionsAction::SHOW_FLOATING : OptionsAction::SHOW_DOCKED;
}

void OptionsPanel::performAction(OptionsAction action) {
    canvas_.endOptionEdit();
    hide();
    temporaryCrop_ = false;
    obscured_ = false;
    hidden_ = action == OptionsAction::HIDE;
    if (action == OptionsAction::DOCK)
        mode_ = OptionsPanelMode::DOCKED;
    else if (action == OptionsAction::UNDOCK)
        mode_ = OptionsPanelMode::FLOATING;
    if (!hidden_)
        refresh();
}

bool OptionsPanel::preferLeft(const CRect& bar, const CRect& bounds, int width) const {
    const int left = bar.left - bounds.left;
    const int right = bounds.right - bar.right;
    if (left < width || right < width)
        return left > right;

    // When both sides fit, keep the panel outside the capture if possible.
    if (canvas_.hasElementOfType(ElementType::etCrop)) {
        const auto crop = canvas_.lastCrop();
        POINT center = canvas_.imageToClient({ crop.X + crop.Width / 2, crop.Y + crop.Height / 2 });
        ::ClientToScreen(view_, &center);
        return bar.CenterPoint().x < center.x;
    }
    return false;
}

CRect OptionsPanel::visibleDrawingRect() const {
    const CRect drawing(canvas_.drawingBounds());
    if (drawing.IsRectEmpty())
        return CRect(0, 0, 0, 0);
    CRect visible(canvas_.imageToClient(drawing.TopLeft()), canvas_.imageToClient(drawing.BottomRight()));
    // At fractional zoom the two edges of a thin stroke can round to the same pixel.
    if (canvas_.getZoomFactor() < 1.f)
        visible.InflateRect(1, 1);
    CRect view;
    ::GetClientRect(view_, &view);
    visible.IntersectRect(visible, view);
    ::MapWindowPoints(view_, nullptr, reinterpret_cast<POINT*>(&visible), 2);
    return visible;
}

CRect OptionsPanel::visibleBounds() const {
    CRect bounds(0, 0, 0, 0);
    if (active_ && host().IsWindowVisible())
        host().GetWindowRect(bounds);
    return bounds;
}

void OptionsPanel::reposition() {
    if (active_ && !positioning_ && host().IsWindow())
        position(CRect(0, 0, 0, 0));
}

bool OptionsPanel::position(const CRect& avoid) {
    positioning_ = true;
    const bool floating = temporaryCrop_ || mode_ == OptionsPanelMode::FLOATING;
    auto& window = host();
    const int dpi = DPIHelper::GetDpiForWindow(floating && positioned_ ? window.m_hWnd : toolbar_);
    const auto size = window.layout(*active_, dpi);
    CRect outer, client, bar;
    window.GetWindowRect(outer);
    window.GetClientRect(client);
    ::GetWindowRect(toolbar_, &bar);
    const int width = size.cx + outer.Width() - client.Width();
    const int height = size.cy + outer.Height() - client.Height();
    bool left = false;
    CRect bounds(0, 0, 0, 0);
    int x, y;
    if (windowed_ && !floating) {
        ::MapWindowPoints(nullptr, editor_, reinterpret_cast<POINT*>(&bar), 2);
        x = bar.right;
        y = bar.top + Toolbar::CORNER_DIAMETER;
    } else {
        MONITORINFO mi { sizeof(MONITORINFO) };
        ::GetMonitorInfo(
            ::MonitorFromWindow(floating && positioned_ ? window.m_hWnd : toolbar_, MONITOR_DEFAULTTONEAREST), &mi);
        bounds = windowed_ ? mi.rcWork : mi.rcMonitor;
        left = !floating && preferLeft(bar, bounds, width);
        x = left ? bar.left - width : bar.right;
        y = bar.top + Toolbar::CORNER_DIAMETER;
        if (floating && positioned_) {
            x = outer.left - FRAME_INSET;
            y = outer.top - FRAME_INSET;
        }
        x = std::clamp(x, int(bounds.left), std::max(int(bounds.left), int(bounds.right) - width));
        const int minY = bounds.top + (floating ? 0 : Toolbar::CORNER_DIAMETER);
        y = std::clamp(y, minY, std::max(minY, int(bounds.bottom) - height));
    }

    CRect panel(x, y, x + width, y + height);
    if (!avoid.IsRectEmpty()) {
        // Child windows use editor coordinates, floating windows use screen coordinates.
        CRect object(avoid);
        if (windowed_ && !floating)
            ::MapWindowPoints(nullptr, editor_, reinterpret_cast<POINT*>(&object), 2);
        if (!PlaceOptionsPanel(panel, object, bounds, floating)) {
            positioning_ = false;
            return false;
        }
    }

    if (floating) {
        positioned_ = true;
    } else if (!windowed_) {
        // Keep the join below the toolbar corner even when dragging against a monitor edge.
        const int barX = left ? x + width : x - bar.Width();
        const int barY = y - Toolbar::CORNER_DIAMETER;
        if (barX != bar.left || barY != bar.top)
            ::SetWindowPos(toolbar_, nullptr, barX, barY, 0, 0, SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOZORDER);
    }

    // The full-screen toolbar can be topmost independently of the editor (Alt+Tab).
    HWND insertAfter = HWND_TOP;
    UINT flags = SWP_NOACTIVATE | SWP_NOOWNERZORDER;
    if (windowed_) {
        if (floating)
            flags |= SWP_NOZORDER;
    } else if ((::GetWindowLong(toolbar_, GWL_EXSTYLE) | ::GetWindowLong(editor_, GWL_EXSTYLE)) & WS_EX_TOPMOST) {
        insertAfter = HWND_TOPMOST;
    } else if (window.GetExStyle() & WS_EX_TOPMOST) {
        insertAfter = HWND_NOTOPMOST;
    }
    window.position(insertAfter, panel, left, flags);
    positioning_ = false;
    return true;
}

bool OptionsPanel::contains(HWND window) const {
    return active_ && (window == host().m_hWnd || host().IsChild(window));
}

bool OptionsPanel::preTranslate(MSG* message) {
    if (!active_ || message->message != WM_KEYDOWN)
        return false;
    const bool inside = contains(message->hwnd);
    if (message->wParam == VK_TAB && (inside || (message->hwnd == view_ && !canvas_.getCurrentlyEditedTextElement()))) {
        if (inside) {
            TCHAR name[32] { };
            ::GetClassName(message->hwnd, name, 32);
            if (!lstrcmpi(name, WC_COMBOBOX))
                ::SendMessage(message->hwnd, CB_SHOWDROPDOWN, FALSE, 0);
        }
        HWND target = ::GetNextDlgTabItem(host(), inside ? message->hwnd : nullptr, ::GetKeyState(VK_SHIFT) < 0);
        if (target)
            ::SetFocus(target);
        return true;
    }
    if (!inside)
        return false;
    if (message->wParam == VK_RETURN || message->wParam == VK_ESCAPE) {
        TCHAR name[32] { };
        ::GetClassName(message->hwnd, name, 32);
        if (!lstrcmpi(name, WC_COMBOBOX) && ::SendMessage(message->hwnd, CB_GETDROPPEDSTATE, 0, 0))
            return false;
        if (message->wParam == VK_RETURN && !lstrcmpi(name, WC_BUTTON)) {
            ::SendMessage(message->hwnd, BM_CLICK, 0, 0);
            return true;
        }
        ::SetFocus(view_);
        return true;
    }
    return false;
}

void OptionsPanel::enable(bool enabled) {
    if (palette_->IsWindow())
        palette_->EnableWindow(enabled);
    if (dock_->IsWindow())
        dock_->EnableWindow(enabled);
}
}
