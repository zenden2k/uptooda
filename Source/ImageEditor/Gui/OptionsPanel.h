#pragma once

#include <map>
#include <memory>

#include "ImageEditor/Options.h"
#include "atlheaders.h"

namespace ImageEditor {
class Canvas;
class OptionsPage;
class OptionsHost;

// Values are persisted in the editor settings.
enum class OptionsPanelMode { DOCKED = 0, FLOATING = 1, HIDDEN = 2 };

class OptionsPanel {
public:
    OptionsPanel(HWND editor, HWND toolbar, HWND view, Canvas& canvas, bool windowed, OptionsPanelMode mode);
    ~OptionsPanel();
    void refresh(bool cropFinished = false);
    void reposition();
    void setMode(OptionsPanelMode mode);
    OptionsPanelMode preferredMode() const {
        return temporaryCrop_ ? OptionsPanelMode::HIDDEN : mode_;
    }
    OptionsPanelMode nextMode() const;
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
    bool temporaryCrop_ = false;
    bool positioned_ = false;
    bool positioning_ = false;
    std::unique_ptr<OptionsHost> dock_;
    std::unique_ptr<OptionsHost> palette_;
    std::map<DrawingToolType, std::unique_ptr<OptionsPage>> pages_;
    OptionsPage* active_ = nullptr;
    OptionsHost& host() const;
    bool preferLeft(const CRect& bar, const CRect& bounds, int width) const;
};
}
