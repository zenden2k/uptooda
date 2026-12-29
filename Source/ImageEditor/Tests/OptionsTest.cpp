#include <gtest/gtest.h>

#include "Core/Settings/WtlGuiSettings.h"
#include "Core/SettingsManager.h"
#include "ImageEditor/Gui/OptionsPanel.h"
#include "ImageEditor/Gui/OptionsPanelPlacement.h"
#include "ImageEditor/Options.h"

namespace ImageEditor {
namespace {
ImageEditorSettingsStruct LegacySettings() {
    ImageEditorSettingsStruct settings { };
    settings.PenSize = 9;
    settings.RoundingRadius = 11;
    settings.BlurRadius = 3.5f;
    settings.ForegroundColor = Gdiplus::Color(220, 32, 54);
    settings.BackgroundColor = Gdiplus::Color(42, 78, 123);
    WinUtils::StringToFont(L"Arial,12,b,204", &settings.Font);
    return settings;
}

TEST(EditorOptions, IndependentCopiesAndPerToolDefaults) {
    OptionCollection defaults(LegacySettings());
    auto& line = defaults.forTool(DrawingToolType::dtLine);
    EXPECT_EQ(defaults.foregroundColor().GetValue(),
              defaults.forTool(DrawingToolType::dtMarker).get<Gdiplus::Color>(OptionId::FOREGROUND).GetValue());
    int changes = 0;
    OptionList first(line);
    first.setListener([&](const AbstractOption& option, const OptionValue& before, DWORD) {
        ++changes;
        EXPECT_EQ(OptionId::PEN_SIZE, option.Id);
        EXPECT_EQ(9, std::get<int>(before));
    });
    OptionList second(first);
    EXPECT_TRUE(first.set(OptionId::PEN_SIZE, 18));
    EXPECT_FALSE(first.set(OptionId::PEN_SIZE, 18));
    EXPECT_FALSE(first.set(OptionId::PEN_SIZE, -1));
    EXPECT_FALSE(first.set(OptionId::PEN_SIZE, true));
    EXPECT_FALSE(first.set(OptionId::ROUNDING, 1));
    EXPECT_EQ(9, second.get<int>(OptionId::PEN_SIZE));
    EXPECT_TRUE(second.set(OptionId::PEN_SIZE, 7));
    defaults.remember(first);
    EXPECT_EQ(1, changes);
    EXPECT_EQ(18, line.get<int>(OptionId::PEN_SIZE));
    EXPECT_EQ(9, defaults.forTool(DrawingToolType::dtArrow).get<int>(OptionId::PEN_SIZE));
}

TEST(EditorOptions, CanvasColorsAreSharedButElementsKeepTheirOwnColors) {
    using enum DrawingToolType;
    using enum OptionId;
    const auto settings = LegacySettings();
    OptionCollection defaults(settings);
    OptionList element(defaults.forTool(dtFilledRectangle));
    const Gdiplus::Color foreground(12, 34, 56);
    const Gdiplus::Color background(78, 90, 12);
    defaults.setColors(foreground, background);
    EXPECT_EQ(settings.ForegroundColor.GetValue(), element.get<Gdiplus::Color>(FOREGROUND).GetValue());
    EXPECT_EQ(settings.BackgroundColor.GetValue(), element.get<Gdiplus::Color>(BACKGROUND).GetValue());

    element.set(FOREGROUND, Gdiplus::Color(1, 2, 3));
    element.set(BACKGROUND, Gdiplus::Color(4, 5, 6));
    element.set(PEN_SIZE, 17);
    defaults.remember(element);
    EXPECT_EQ(17, defaults.forTool(dtFilledRectangle).get<int>(PEN_SIZE));
    for (auto type : { dtMarker, dtPen, dtArrow, dtFilledRectangle, dtText, dtSpeechBalloon }) {
        EXPECT_EQ(foreground.GetValue(), defaults.forTool(type).get<Gdiplus::Color>(FOREGROUND).GetValue());
    }
    for (auto type : { dtText, dtFilledRectangle, dtSpeechBalloon, dtStepNumber }) {
        EXPECT_EQ(background.GetValue(), defaults.forTool(type).get<Gdiplus::Color>(BACKGROUND).GetValue());
    }
    const auto& step = defaults.forTool(dtStepNumber);
    EXPECT_EQ(nullptr, step.find(FOREGROUND));
    ASSERT_NE(nullptr, step.find(TEXT_COLOR));
    EXPECT_EQ(settings.TextColor.GetValue(), step.get<Gdiplus::Color>(TEXT_COLOR).GetValue());
    OptionList number(step);
    EXPECT_TRUE(number.set(TEXT_COLOR, Gdiplus::Color(32, 64, 96)));
    defaults.remember(number);
    EXPECT_EQ(Gdiplus::Color(32, 64, 96).GetValue(), step.get<Gdiplus::Color>(TEXT_COLOR).GetValue());
    EXPECT_EQ(foreground.GetValue(), defaults.foregroundColor().GetValue());
    EXPECT_EQ(settings.TextColor.GetValue(), defaults.forTool(dtText).get<Gdiplus::Color>(TEXT_COLOR).GetValue());
}

TEST(EditorOptions, CanvasSettingsRoundTripOutsideToolOptions) {
    using enum OptionsPanelMode;
    for (auto mode : { DOCKED, FLOATING, HIDDEN, HIDDEN_FLOATING }) {
        auto settings = LegacySettings();
        settings.OptionsPanelMode = static_cast<int>(mode);
        OptionCollection options(settings);
        SettingsManager writer;
        settings.bindCanvasSettings(writer["ImageEditor"]);
        options.bind(writer["ImageEditor"]["Options"]);
        SimpleXml xml;
        auto root = xml.getRoot("Settings");
        writer.saveToXmlNode(root);
        auto tools = root.GetChild("ImageEditor").GetChild("Options");
        EXPECT_TRUE(tools.GetChild("FilledRectangle").GetChild("ForegroundColor", false).IsNull());
        EXPECT_TRUE(tools.GetChild("FilledRectangle").GetChild("BackgroundColor", false).IsNull());

        // Older files can contain overrides for each tool.
        tools.GetChild("FilledRectangle").GetChild("ForegroundColor").SetText("rgba(1,2,3,1.0000)");
        ImageEditorSettingsStruct restored { };
        restored.OptionsPanelMode = -1;
        SettingsManager reader;
        restored.bindCanvasSettings(reader["ImageEditor"]);
        reader.loadFromXmlNode(root);
        EXPECT_EQ(static_cast<int>(mode), restored.OptionsPanelMode);
        OptionCollection loaded(restored);
        SettingsManager toolReader;
        loaded.bind(toolReader["ImageEditor"]["Options"]);
        toolReader.loadFromXmlNode(root);
        const auto& rect = loaded.forTool(DrawingToolType::dtFilledRectangle);
        EXPECT_EQ(settings.ForegroundColor.GetValue(), rect.get<Gdiplus::Color>(OptionId::FOREGROUND).GetValue());
        EXPECT_EQ(settings.BackgroundColor.GetValue(), rect.get<Gdiplus::Color>(OptionId::BACKGROUND).GetValue());
    }
}

TEST(EditorOptions, PanelPlacementAvoidsDrawing) {
    const RECT bounds { -800, 0, 0, 600 };
    const RECT original { -600, 50, -300, 150 };
    RECT panel = original;
    const RECT object { -400, 20, -100, 400 };
    EXPECT_FALSE(PlaceOptionsPanel(panel, object, bounds, false));
    EXPECT_TRUE(EqualRect(&panel, &original));
    EXPECT_TRUE(PlaceOptionsPanel(panel, object, bounds, true));
    EXPECT_EQ(-400, panel.right);
    EXPECT_EQ(50, panel.top);
    EXPECT_TRUE(PlaceOptionsPanel(panel, object, bounds, false));
    EXPECT_FALSE(PlaceOptionsPanel(panel, bounds, bounds, true));
    EXPECT_TRUE(PlaceOptionsPanel(panel, { -800, 0, 0, 250 }, bounds, true));
    EXPECT_EQ(250, panel.top);
    EXPECT_TRUE(PlaceOptionsPanel(panel, { -800, 250, 0, 600 }, bounds, true));
    EXPECT_EQ(250, panel.bottom);
    EXPECT_TRUE(PlaceOptionsPanel(panel, { -800, 0, -500, 600 }, bounds, true));
    EXPECT_EQ(-500, panel.left);
    EXPECT_EQ(-200, panel.right);
}

TEST(EditorOptions, ShadowsDefaultToEnabledForMovableAnnotations) {
    using enum DrawingToolType;
    OptionCollection options(LegacySettings());
    for (auto type : { dtLine, dtArrow, dtRectangle, dtFilledRectangle, dtRoundedRectangle, dtFilledRoundedRectangle,
                       dtEllipse, dtFilledEllipse, dtText, dtSpeechBalloon, dtStepNumber }) {
        auto& list = options.forTool(type);
        SCOPED_TRACE(list.name());
        EXPECT_TRUE(list.get<bool>(OptionId::SHADOW));
        EXPECT_TRUE(list.set(OptionId::SHADOW, false));
    }
    for (auto type :
         { dtBlur, dtBlurringRectangle, dtPixelateRectangle, dtPen, dtBrush, dtMarker, dtCrop, dtSelection }) {
        EXPECT_EQ(nullptr, options.forTool(type).find(OptionId::SHADOW));
    }
}

TEST(EditorOptions, TextFrameDefaultsAndLimits) {
    using enum OptionId;
    OptionCollection options(LegacySettings());
    auto& text = options.forTool(DrawingToolType::dtText);
    EXPECT_TRUE(text.get<bool>(FILL));
    EXPECT_EQ(2, text.get<int>(PEN_SIZE));
    EXPECT_EQ(8, text.get<int>(ROUNDING));
    for (auto id : { PEN_SIZE, ROUNDING }) {
        ASSERT_NE(nullptr, text.find(id));
        EXPECT_EQ(OptionKind::SLIDER, text.find(id)->kind());
        EXPECT_FALSE(text.set(id, -1));
        EXPECT_TRUE(text.set(id, 50));
        EXPECT_TRUE(text.set(id, 0));
    }
}

TEST(EditorOptions, ColorControlsAreConsecutive) {
    using enum DrawingToolType;
    const OptionCollection options(LegacySettings());
    for (auto type :
         { dtFilledRectangle, dtFilledRoundedRectangle, dtFilledEllipse, dtText, dtSpeechBalloon, dtStepNumber }) {
        const auto& list = options.forTool(type);
        SCOPED_TRACE(list.name());
        const auto& items = list.items();
        std::vector<size_t> positions;
        for (size_t i = 0; i < items.size(); ++i) {
            if (items[i]->kind() == OptionKind::COLOR)
                positions.push_back(i);
        }
        ASSERT_EQ(type == dtSpeechBalloon || type == dtText ? 3u : 2u, positions.size());
        EXPECT_EQ(positions.size(), positions.back() - positions.front() + 1);
    }
}

TEST(EditorOptions, SettingsRoundTrip) {
    auto legacy = LegacySettings();
    OptionCollection options(legacy);
    auto& balloon = options.forTool(DrawingToolType::dtSpeechBalloon);
    LOGFONT font { };
    WinUtils::StringToFont(L"Tahoma,18,bi,204", &font);
    balloon.set(OptionId::FONT, font);
    balloon.set(OptionId::SHAPE, 1);
    const Gdiplus::Color color(166, 12, 34, 56);
    balloon.set(OptionId::TEXT_COLOR, color);
    auto& text = options.forTool(DrawingToolType::dtText);
    text.set(OptionId::PEN_SIZE, 4);
    text.set(OptionId::ROUNDING, 12);
    text.set(OptionId::SHADOW, false);
    auto& pixels = options.forTool(DrawingToolType::dtPixelateRectangle);
    pixels.set(OptionId::BLUR, 6.75f);
    pixels.set(OptionId::INVERT, true);
    auto& step = options.forTool(DrawingToolType::dtStepNumber);
    step.set(OptionId::FIRST_NUMBER, 20);
    step.set(OptionId::TEXT_COLOR, color);

    SimpleXml xml;
    auto root = xml.getRoot("Settings");
    SettingsManager writer;
    options.bind(writer["ImageEditor"]["Options"]);
    writer.saveToXmlNode(root);
    OptionCollection restored(legacy);
    SettingsManager reader;
    restored.bind(reader["ImageEditor"]["Options"]);
    SimpleXml loaded;
    ASSERT_TRUE(loaded.LoadFromString(xml.ToString()));
    reader.loadFromXmlNode(loaded.getRoot("Settings", false));
    const auto& restoredBalloon = restored.forTool(DrawingToolType::dtSpeechBalloon);
    EXPECT_EQ(1, restoredBalloon.get<int>(OptionId::SHAPE));
    EXPECT_EQ(color.GetValue(), restoredBalloon.get<Gdiplus::Color>(OptionId::TEXT_COLOR).GetValue());
    EXPECT_TRUE(EqualOptionValues(font, restoredBalloon.get<LOGFONT>(OptionId::FONT)));
    const auto& restoredText = restored.forTool(DrawingToolType::dtText);
    EXPECT_TRUE(EqualOptionValues(legacy.Font, restoredText.get<LOGFONT>(OptionId::FONT)));
    EXPECT_EQ(4, restoredText.get<int>(OptionId::PEN_SIZE));
    EXPECT_EQ(12, restoredText.get<int>(OptionId::ROUNDING));
    EXPECT_FALSE(restoredText.get<bool>(OptionId::SHADOW));
    const auto& restoredPixels = restored.forTool(DrawingToolType::dtPixelateRectangle);
    EXPECT_EQ(6.75f, restoredPixels.get<float>(OptionId::BLUR));
    EXPECT_TRUE(restoredPixels.get<bool>(OptionId::INVERT));
    const auto& restoredStep = restored.forTool(DrawingToolType::dtStepNumber);
    EXPECT_EQ(20, restoredStep.get<int>(OptionId::FIRST_NUMBER));
    EXPECT_EQ(color.GetValue(), restoredStep.get<Gdiplus::Color>(OptionId::TEXT_COLOR).GetValue());
}

TEST(EditorOptions, MissingAndOutOfRangeValuesKeepDefaults) {
    OptionCollection options(LegacySettings());
    SimpleXml xml;
    ASSERT_TRUE(
        xml.LoadFromString("<Settings><Arrow><PenSize>999</PenSize><ArrowType>5</ArrowType></Arrow></Settings>"));
    SettingsManager reader;
    options.bind(reader.root());
    reader.loadFromXmlNode(xml.getRoot("Settings"));
    auto& arrow = options.forTool(DrawingToolType::dtArrow);
    EXPECT_EQ(9, arrow.get<int>(OptionId::PEN_SIZE));
    EXPECT_EQ(0, arrow.get<int>(OptionId::ARROW));
    EXPECT_EQ(11, options.forTool(DrawingToolType::dtRoundedRectangle).get<int>(OptionId::ROUNDING));
}
}
}
