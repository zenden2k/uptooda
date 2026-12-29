#pragma once

#include <functional>
#include <map>
#include <memory>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

#include "BasicTypes.h"

class SettingsNode;
struct ImageEditorSettingsStruct;

namespace ImageEditor {

enum class DrawingToolType {
    dtNone,
    dtPen,
    dtBrush,
    dtLine,
    dtArrow,
    dtRectangle,
    dtFilledRectangle,
    dtText,
    dtCrop,
    dtMove,
    dtSelection,
    dtBlur,
    dtBlurringRectangle,
    dtPixelateRectangle,
    dtColorPicker,
    dtRoundedRectangle,
    dtEllipse,
    dtFilledRoundedRectangle,
    dtFilledEllipse,
    dtMarker,
    dtStepNumber,
    dtSpeechBalloon,
    ZOOM
};


enum class OptionId {
    FOREGROUND,
    BACKGROUND,
    PEN_SIZE,
    ROUNDING,
    BLUR,
    INVERT,
    BORDER,
    ARROW,
    SHAPE,
    FONT,
    TEXT_COLOR,
    ALIGNMENT,
    FILL,
    SHADOW,
    STEP_SIZE,
    FIRST_NUMBER
};
enum class OptionKind { COLOR, SLIDER, NUMBER, CHECK, CHOICE, FONT };
using OptionValue = std::variant<int, float, bool, Gdiplus::Color, LOGFONT>;

class AbstractOption {
public:
    AbstractOption(OptionId id, const char* name, int minValue, int maxValue, int scale);
    virtual ~AbstractOption() = default;
    virtual std::unique_ptr<AbstractOption> clone() const = 0;
    virtual OptionKind kind() const = 0;
    virtual OptionValue value() const = 0;
    virtual bool accepts(const OptionValue& value) const = 0;
    const OptionId Id;
    const char* const Name;
    const int Minimum;
    const int Maximum;
    const int Scale;

private:
    friend class OptionList;
    virtual void assign(const OptionValue& value) = 0;
    friend void myFromString(const std::string& text, AbstractOption& option);
};

template <class T, OptionKind Kind>
class TypedOption final : public AbstractOption {
public:
    TypedOption(OptionId id, const char* name, T value, int minValue = 0, int maxValue = 0, int scale = 1) :
        AbstractOption(id, name, minValue, maxValue, scale), value_(value) {
    }
    OptionKind kind() const override {
        return Kind;
    }
    OptionValue value() const override {
        return value_;
    }
    std::unique_ptr<AbstractOption> clone() const override {
        return std::make_unique<TypedOption>(*this);
    }
    bool accepts(const OptionValue& value) const override {
        const auto* v = std::get_if<T>(&value);
        if (!v)
            return false;
        if constexpr (std::is_same_v<T, int> || std::is_same_v<T, float>) {
            return *v >= Minimum && *v <= Maximum;
        }
        return true;
    }

private:
    void assign(const OptionValue& value) override {
        value_ = std::get<T>(value);
    }
    T value_;
};

using ColorOption = TypedOption<Gdiplus::Color, OptionKind::COLOR>;
using FontOption = TypedOption<LOGFONT, OptionKind::FONT>;
using SliderOption = TypedOption<int, OptionKind::SLIDER>;
using RadiusOption = TypedOption<float, OptionKind::SLIDER>;
using NumberOption = TypedOption<int, OptionKind::NUMBER>;
using BoolOption = TypedOption<bool, OptionKind::CHECK>;
using ChoiceOption = TypedOption<int, OptionKind::CHOICE>;

bool EqualOptionValues(const OptionValue& a, const OptionValue& b);

class OptionList {
public:
    using Listener = std::function<void(const AbstractOption&, const OptionValue&, DWORD)>;
    OptionList(DrawingToolType type, const char* name);
    OptionList(const OptionList& other);
    OptionList& operator=(const OptionList&) = delete;
    DrawingToolType type() const {
        return type_;
    }
    const char* name() const {
        return name_;
    }
    const auto& items() const {
        return items_;
    }
    const AbstractOption* find(OptionId id) const;
    template <class T>
    T get(OptionId id, T fallback = { }) const {
        const auto* option = find(id);
        return option ? std::get<T>(option->value()) : fallback;
    }
    bool set(OptionId id, const OptionValue& value, DWORD fontMask = 0);
    void bind(SettingsNode& node);
    void setListener(Listener listener) {
        listener_ = std::move(listener);
    }

private:
    friend class OptionCollection;
    friend class TextElement;
    friend class Canvas;
    // Restore history or synchronize RichEdit and numbering without creating another edit.
    void sync(OptionId id, const OptionValue& value);
    template <class Option, class... Args>
    void add(Args&&... args) {
        items_.push_back(std::make_unique<Option>(std::forward<Args>(args)...));
    }
    DrawingToolType type_;
    const char* name_;
    std::vector<std::unique_ptr<AbstractOption>> items_;
    Listener listener_;
};

class OptionCollection {
public:
    explicit OptionCollection(const ImageEditorSettingsStruct& legacy);
    OptionList& forTool(DrawingToolType type) {
        return lists_.at(type);
    }
    const OptionList& forTool(DrawingToolType type) const {
        return lists_.at(type);
    }
    Gdiplus::Color foregroundColor() const {
        return foregroundColor_;
    }
    Gdiplus::Color backgroundColor() const {
        return backgroundColor_;
    }
    void setColors(Gdiplus::Color foreground, Gdiplus::Color background);
    void remember(const OptionList& list);
    void bind(SettingsNode& node);

private:
    Gdiplus::Color foregroundColor_;
    Gdiplus::Color backgroundColor_;
    std::map<DrawingToolType, OptionList> lists_;
};

}
