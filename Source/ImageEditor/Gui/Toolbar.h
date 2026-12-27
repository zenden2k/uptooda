#ifndef IMAGEEDITOR_GUI_TOOLBAR_H
#define IMAGEEDITOR_GUI_TOOLBAR_H

#include "atlheaders.h"

#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include "3rdpart/GdiPlusH.h"
#include "Core/Utils/CoreTypes.h"

constexpr UINT MTBM_DROPDOWNMOUSEDOWN = WM_USER + 400;
constexpr UINT MTBM_OPTIONS_ACTION = WM_USER + 401;
constexpr UINT MTBM_TOOLBAR_MOVED = WM_USER + 402;
constexpr UINT MTBM_APPLY = WM_USER + 405;
constexpr UINT MTBM_CANCEL = WM_USER + 406;
constexpr UINT MTBM_DROPDOWNCLICKED = WM_USER + 409;
namespace ImageEditor {

enum class OptionsAction;

class OptionsButton : public CWindowImpl<OptionsButton, CButton, CControlWinTraits> {
public:
    static constexpr int HEIGHT = 18;

    BEGIN_MSG_MAP(OptionsButton)
    MESSAGE_HANDLER(WM_ERASEBKGND, onEraseBackground)
    MESSAGE_HANDLER(WM_MOUSEMOVE, onMouse)
    MESSAGE_HANDLER(WM_MOUSELEAVE, onMouse)
    END_MSG_MAP()

    void create(HWND parent, UINT id, OptionsAction action, bool tabStop);
    void setAction(OptionsAction action);
    void draw(const DRAWITEMSTRUCT& item);
    void invoke(HWND editor) const;

private:
    CToolTipCtrl tooltip_;
    OptionsAction action_ { };
    bool hovered_ = false;
    LRESULT onEraseBackground(UINT, WPARAM, LPARAM, BOOL&) {
        // The owner paints the entire button, including the background.
        return TRUE;
    }
    LRESULT onMouse(UINT message, WPARAM, LPARAM, BOOL& handled);
};

class Toolbar : public CWindowImpl<Toolbar> {
public:
    typedef CWindowImpl<Toolbar> TParent;
    enum Orientation { orHorizontal, orVertical };
    enum ItemState { isNormal, isHover, isDown, isDropDown };
    enum ItemType { itButton, itComboButton, itTinyCombo, itLabel };
    static constexpr int kTinyComboDropdownTimer = 42;
    static constexpr int ID_TOGGLE_OPTIONS = 12001;
    static constexpr int CORNER_DIAMETER = 7;
    static constexpr COLORREF BORDER_COLOR = RGB(1, 87, 124);
    class ToolbarItemDelegate;
    struct Item {
        CString title;
        int command;
        std::shared_ptr<Gdiplus::Bitmap> icon;
        CString hint;
        ItemState state;
        bool enabled;
        bool checkable;
        RECT rect;
        ItemType type;
        int group;
        bool isChecked;
        ToolbarItemDelegate* itemDelegate;
        Item(CString title, std::shared_ptr<Gdiplus::Bitmap> icon, int command, CString hint = CString(),
             ItemType type = itButton, bool checkable = false, int group = -1) {
            this->title = title;
            this->icon = icon;
            this->command = command;
            state = isNormal;
            memset(&rect, 0, sizeof(rect));
            this->type = type;
            this->hint = hint;
            this->checkable = checkable;
            isChecked = false;
            this->group = group;
            itemDelegate = 0;
            enabled = true;
        }
    };

    class ToolbarItemDelegate {
    public:
        virtual ~ToolbarItemDelegate() {
        }
        virtual SIZE CalcItemSize(Item& item, int x, int y, float dpiScaleX, float dpiScaleY) = 0;
        virtual void DrawItem(Item& item, Gdiplus::Graphics* gr, int, int y, float dpiScaleX, float dpiScaleY) = 0;
        virtual void OnClick(int x, int y, float dpiScaleX, float dpiScaleY) { };
        virtual std::vector<std::pair<RECT, CString>> getSubItemsHints() {
            return { };
        };
        virtual bool needClick() {
            return true;
        };
    };

    explicit Toolbar(Orientation orientation, bool showOptionsToggle = false);
    ~Toolbar() override;
    bool Create(HWND parent, bool topMost = false, bool child = false, COLORREF backgroundColor = RGB(255, 50, 56),
                bool roundedBorder = true);
    int addButton(const Item& item);
    DECLARE_WND_CLASS_EX(L"ImageEditor_Toolbar", CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS, COLOR_APPWORKSPACE);
    int getItemAtPos(int clientX, int clientY) const;
    int getItemIndexByCommand(int command) const;
    Item* getItem(int index);
    void repaintItem(int index);
    void clickButton(int index);
    void setOptionsAction(std::optional<OptionsAction> action);
    void setMovable(bool value);
    void setShowButtonText(bool show);
    void enableButton(int index, bool enable);
    Orientation orientation() const;
    void setMoveParent(bool move);
    void update();

    BEGIN_MSG_MAP(Toolbar)
    MESSAGE_HANDLER(WM_CREATE, OnCreate)
    MESSAGE_HANDLER(WM_PAINT, OnPaint)
    MESSAGE_HANDLER(WM_MOUSEMOVE, OnMouseMove)
    MESSAGE_HANDLER(WM_MOUSELEAVE, OnMouseLeave)
    MESSAGE_HANDLER(WM_NCHITTEST, OnNcHitTest)
    MESSAGE_HANDLER(WM_LBUTTONDOWN, OnLButtonDown)
    MESSAGE_HANDLER(WM_LBUTTONUP, OnLButtonUp)
    MESSAGE_HANDLER(WM_RBUTTONDOWN, OnRButtonDown)
    MESSAGE_HANDLER(WM_RBUTTONUP, OnRButtonUp)
    MESSAGE_HANDLER(WM_ERASEBKGND, OnEraseBackground)
    MESSAGE_HANDLER(WM_ACTIVATE, OnActivate)
    MESSAGE_HANDLER(WM_WINDOWPOSCHANGED, onPositionChanged)
    MESSAGE_HANDLER(WM_TIMER, OnTimer)
    MESSAGE_HANDLER(WM_CLOSE, OnClose)
    MESSAGE_HANDLER(WM_DRAWITEM, OnDrawItem)
    MESSAGE_HANDLER(WM_DPICHANGED, OnDPICHanged)
    MESSAGE_HANDLER(WM_SETTINGCHANGE, OnSettingChange)
    COMMAND_ID_HANDLER(ID_TOGGLE_OPTIONS, onToggleOptions)
    END_MSG_MAP()

    // Handler prototypes (uncomment arguments if needed):
    //    LRESULT MessageHandler(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/)
    //    LRESULT CommandHandler(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/)
    //    LRESULT NotifyHandler(int /*idCtrl*/, LPNMHDR /*pnmh*/, BOOL& /*bHandled*/)
    LRESULT OnCreate(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/);
    LRESULT onPositionChanged(UINT, WPARAM, LPARAM, BOOL& handled);
    LRESULT onToggleOptions(WORD, WORD, HWND, BOOL&);
    LRESULT OnActivate(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/);
    LRESULT OnPaint(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/);
    LRESULT OnMouseMove(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/);
    LRESULT OnMouseLeave(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/);
    LRESULT OnLButtonDown(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/);
    LRESULT OnLButtonUp(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/);
    LRESULT OnRButtonDown(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/);
    LRESULT OnRButtonUp(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/);
    LRESULT OnEraseBackground(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/);
    LRESULT OnNcHitTest(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/);
    LRESULT OnTimer(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/);
    LRESULT OnClose(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/);
    LRESULT OnDrawItem(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/);
    LRESULT OnDPICHanged(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/);
    LRESULT OnSettingChange(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/);
    SIZE CalcItemSize(Gdiplus::Graphics* gr, int index, int x, int y, bool expand = false);
    int AutoSize();
    void setDPI(int newDpiX = 0, int newDpiY = 0);
    void CreateToolTipForItem(size_t index);
    void updateTooltipForItem(size_t index);
    CToolTipCtrl tooltip_;
    bool roundedBorder_ = true;

protected:
    Orientation orientation_;
    std::vector<Item> buttons_;
    int selectedItemIndex_;
    void drawItem(int itemIndex, Gdiplus::Graphics* gr, int, int y);

    bool trackMouse_;
    float dpiScaleX_ = 0;
    float dpiScaleY_ = 0;
    int dpiX_ = 0;
    int dpiY_ = 0;
    std::unique_ptr<Gdiplus::Bitmap> dropDownIcon_, tinyDropDownIcon_;
    int itemMargin_;
    int itemHorPadding_;
    int itemVertPadding_;
    int iconSizeX_;
    int iconSizeY_;
    std::unique_ptr<Gdiplus::Font> font_;
    Gdiplus::Color transparentColor_;
    CFont systemFont_;
    RECT buttonsRect_;
    CBitmap backBuffer_;
    CDC backBufferDc_;
    HBITMAP oldSelectedBm_;
    Gdiplus::TextRenderingHint textRenderingHint_;
    bool movable_;
    bool showButtonText_;
    void updateTextRenderingHint();
    bool isPointInComboButtonDropdownArea(int x, int y, const Item& item);
    bool isPointInTinyComboButtonDropdownArea(int x, int y, const Item& item);

    bool showOptionsToggle_;
    OptionsButton toggle_;
    int firstItemY() const;
    bool moveParent_;
};
}
#endif
