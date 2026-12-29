#include "Options.h"

#include <algorithm>
#include <cstring>
#include <richedit.h>

#include "Core/Settings/WtlGuiSettings.h"
#include "Core/SettingsManager.h"

namespace ImageEditor {

AbstractOption::AbstractOption(OptionId id, const char* name, int minValue, int maxValue, int scale) :
    Id(id), Name(name), Minimum(minValue), Maximum(maxValue), Scale(scale) {
}

// SettingsNodeVariant finds these converters by argument-dependent lookup.
std::string myToString(const AbstractOption& option) {
    return std::visit([](const auto& value) { return ::myToString(value); }, option.value());
}

void myFromString(const std::string& text, AbstractOption& option) {
    auto parsed = option.value();
    std::visit([&](auto& value) { ::myFromString(text, value); }, parsed);
    if (option.accepts(parsed))
        option.assign(parsed);
}

bool EqualOptionValues(const OptionValue& a, const OptionValue& b) {
    if (a.index() != b.index())
        return false;
    return std::visit(
        [&](const auto& value) {
            using T = std::decay_t<decltype(value)>;
            const T& other = std::get<T>(b);
            if constexpr (std::is_same_v<T, LOGFONT>) {
                return std::memcmp(&value, &other, sizeof(LOGFONT)) == 0;
            } else if constexpr (std::is_same_v<T, Gdiplus::Color>) {
                return value.GetValue() == other.GetValue();
            } else {
                return value == other;
            }
        },
        a);
}

OptionList::OptionList(DrawingToolType type, const char* name) : type_(type), name_(name) {
}

OptionList::OptionList(const OptionList& other) : OptionList(other.type_, other.name_) {
    for (const auto& option : other.items_)
        items_.push_back(option->clone());
}

const AbstractOption* OptionList::find(OptionId id) const {
    for (const auto& option : items_) {
        if (option->Id == id)
            return option.get();
    }
    return nullptr;
}

void OptionList::sync(OptionId id, const OptionValue& value) {
    for (auto& option : items_) {
        if (option->Id == id && option->accepts(value)) {
            option->assign(value);
            return;
        }
    }
}

bool OptionList::set(OptionId id, const OptionValue& value, DWORD fontMask) {
    for (auto& option : items_) {
        if (option->Id != id || !option->accepts(value))
            continue;
        const auto previous = option->value();
        if (EqualOptionValues(previous, value))
            return false;
        option->assign(value);
        if (listener_)
            listener_(*option, previous, fontMask);
        return true;
    }
    return false;
}

namespace {
bool IsCanvasColor(OptionId id) {
    return id == OptionId::FOREGROUND || id == OptionId::BACKGROUND;
}
}

void OptionList::bind(SettingsNode& node) {
    for (auto& option : items_) {
        if (!IsCanvasColor(option->Id))
            node[option->Name].bind(*option);
    }
}

OptionCollection::OptionCollection(const ImageEditorSettingsStruct& legacy) :
    foregroundColor_(legacy.ForegroundColor), backgroundColor_(legacy.BackgroundColor) {
    using enum DrawingToolType;
    using enum OptionId;
    auto create = [&](DrawingToolType type, const char* name) -> OptionList& {
        return lists_.try_emplace(type, type, name).first->second;
    };
    auto stroke = [&](OptionList& list, bool filled = false) {
        list.add<ColorOption>(FOREGROUND, "ForegroundColor", legacy.ForegroundColor);
        if (filled) {
            list.add<ColorOption>(BACKGROUND, "BackgroundColor", legacy.BackgroundColor);
            list.add<BoolOption>(BORDER, "DrawBorder", legacy.DrawBorder);
        }
        list.add<SliderOption>(PEN_SIZE, "PenSize", std::clamp(legacy.PenSize, 1, 50), 1, 50);
    };
    auto shape = [&](DrawingToolType type, const char* name, bool filled, bool rounded) {
        auto& list = create(type, name);
        stroke(list, filled);
        if (rounded)
            list.add<SliderOption>(ROUNDING, "RoundingRadius", std::clamp(legacy.RoundingRadius, 1, 50), 1, 50);
    };
    auto text = [&](OptionList& list) {
        list.add<FontOption>(FONT, "Font", legacy.Font);
        list.add<ChoiceOption>(ALIGNMENT, "Alignment", int(PFA_LEFT), 1, 3);
        list.add<ColorOption>(TEXT_COLOR, "TextColor", legacy.TextColor);
        list.add<ColorOption>(BACKGROUND, "BackgroundColor", legacy.BackgroundColor);
    };
    auto blur = [&](DrawingToolType type, const char* name) {
        auto& list = create(type, name);
        list.add<RadiusOption>(BLUR, "BlurRadius", std::clamp(legacy.BlurRadius, 1.f, 10.f), 1, 10, 4);
        list.add<BoolOption>(INVERT, "InvertSelection", legacy.InvertSelection);
    };

    create(dtNone, "None");
    create(dtMove, "Move");
    create(dtCrop, "Crop");
    create(dtSelection, "Selection");
    create(dtColorPicker, "Picker");
    create(ZOOM, "Zoom");
    create(dtPen, "Pen").add<ColorOption>(FOREGROUND, "ForegroundColor", legacy.ForegroundColor);
    stroke(create(dtBrush, "Brush"));
    stroke(create(dtMarker, "Marker"));
    create(dtBlur, "Blur").add<SliderOption>(PEN_SIZE, "PenSize", std::clamp(legacy.PenSize, 1, 50), 1, 50);
    stroke(create(dtLine, "Line"));
    auto& arrow = create(dtArrow, "Arrow");
    stroke(arrow);
    arrow.add<ChoiceOption>(ARROW, "ArrowType", legacy.ArrowType == 1 ? 1 : 0, 0, 1);
    shape(dtRectangle, "Rectangle", false, false);
    shape(dtFilledRectangle, "FilledRectangle", true, false);
    shape(dtRoundedRectangle, "RoundedRectangle", false, true);
    shape(dtFilledRoundedRectangle, "FilledRoundedRectangle", true, true);
    shape(dtEllipse, "Ellipse", false, false);
    shape(dtFilledEllipse, "FilledEllipse", true, false);
    blur(dtBlurringRectangle, "BlurringRectangle");
    blur(dtPixelateRectangle, "PixelateRectangle");
    auto& label = create(dtText, "Text");
    text(label);
    label.add<ColorOption>(FOREGROUND, "ForegroundColor", legacy.ForegroundColor);
    label.add<BoolOption>(FILL, "FillBackground", true);
    label.add<SliderOption>(PEN_SIZE, "BorderThickness", 2, 0, 50);
    label.add<SliderOption>(ROUNDING, "RoundingRadius", 8, 0, 50);
    auto& balloon = create(dtSpeechBalloon, "SpeechBalloon");
    balloon.add<ChoiceOption>(SHAPE, "Shape", legacy.SpeechBalloonShape == 1 ? 1 : 0, 0, 1);
    text(balloon);
    stroke(balloon);
    auto& step = create(dtStepNumber, "StepNumber");
    step.add<ColorOption>(TEXT_COLOR, "TextColor", legacy.TextColor);
    step.add<ColorOption>(BACKGROUND, "BackgroundColor", legacy.BackgroundColor);
    step.add<NumberOption>(STEP_SIZE, "FontSize", 14, 1, 100);
    step.add<NumberOption>(FIRST_NUMBER, "InitialValue", 1, 1, 999999);
    for (auto type : { dtLine, dtArrow, dtRectangle, dtFilledRectangle, dtRoundedRectangle, dtFilledRoundedRectangle,
                       dtEllipse, dtFilledEllipse, dtText, dtSpeechBalloon, dtStepNumber }) {
        forTool(type).add<BoolOption>(SHADOW, "Shadow", true);
    }
}

void OptionCollection::setColors(Gdiplus::Color foreground, Gdiplus::Color background) {
    foregroundColor_ = foreground;
    backgroundColor_ = background;
    for (auto& [type, list] : lists_) {
        list.sync(OptionId::FOREGROUND, foreground);
        list.sync(OptionId::BACKGROUND, background);
    }
}

void OptionCollection::remember(const OptionList& list) {
    auto& target = forTool(list.type());
    if (&target == &list)
        return;
    for (const auto& option : list.items()) {
        if (!IsCanvasColor(option->Id))
            target.set(option->Id, option->value());
    }
}

void OptionCollection::bind(SettingsNode& node) {
    for (auto& [type, list] : lists_) {
        if (!list.items().empty())
            list.bind(node[list.name()]);
    }
}
}
