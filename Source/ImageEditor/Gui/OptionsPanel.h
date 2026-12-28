#pragma once

#include <map>
#include <memory>
#include <optional>

#include "ImageEditor/Options.h"
#include "atlheaders.h"

namespace ImageEditor {
class Canvas;
class OptionsPage;
class OptionsHost;

// Values are persisted in the editor settings.
enum class OptionsPanelMode { DOCKED = 0, FLOATING = 1, HIDDEN = 2, HIDDEN_FLOATING = 3 };
enum class OptionsAction { SHOW_DOCKED, SHOW_FLOATING, HIDE, DOCK, UNDOCK };

class OptionsPanel {
public:
    OptionsPanel(HWND editor, HWND toolbar, HWND view, Canvas& canvas, bool windowed, OptionsPanelMode mode);
    ~OptionsPanel();
    void refresh(bool drawingFinished = false);
    void selectionChanged() {
        obscured_ = false;
    }
    void reposition();
    CRect visibleBounds() const;
    void performAction(OptionsAction action);
    OptionsPanelMode preferredMode() const {
        if (!hidden_)
            return mode_;
        return mode_ == OptionsPanelMode::FLOATING ? OptionsPanelMode::HIDDEN_FLOATING : OptionsPanelMode::HIDDEN;
    }
    std::optional<OptionsAction> visibilityAction() const;
    bool preTranslate(MSG* message);
    bool contains(HWND window) const;
    void enable(bool enabled);

private:
    HWND editor_;
    HWND toolbar_;
    HWND view_;
    Canvas& canvas_;
    bool windowed_;
    OptionsPanelMode mode_;
    bool hidden_ = false;
    bool temporaryCrop_ = false;
    bool obscured_ = false;
    bool positioned_ = false;
    bool positioning_ = false;
    std::unique_ptr<OptionsHost> dock_;
    std::unique_ptr<OptionsHost> palette_;
    std::map<DrawingToolType, std::unique_ptr<OptionsPage>> pages_;
    OptionsPage* active_ = nullptr;
    bool hasContent() const;
    void hide();
    OptionsHost& host() const;
    CRect visibleDrawingRect() const;
    bool position(const CRect& avoid);
    bool preferLeft(const CRect& bar, const CRect& bounds, int width) const;
};
}
