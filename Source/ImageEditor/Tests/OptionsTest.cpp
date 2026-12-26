#include <gtest/gtest.h>

#include "Core/Settings/WtlGuiSettings.h"
#include "Core/SettingsManager.h"
#include "ImageEditor/Options.h"

namespace ImageEditor {
namespace {
ImageEditorSettingsStruct LegacySettings() {
    ImageEditorSettingsStruct settings { };
    settings.PenSize = 9;
    settings.RoundingRadius = 11;
    settings.BlurRadius = 3.5f;
    settings.ForegroundColor = Gdiplus::Color(220, 32, 54);
    WinUtils::StringToFont(L"Arial,12,b,204", &settings.Font);
    return settings;
}

TEST(EditorOptions, IndependentCopiesAndPerToolDefaults) {
    OptionCollection defaults(LegacySettings());
    auto& line = defaults.forTool(DrawingToolType::dtLine);
    EXPECT_EQ(Gdiplus::Color(255, 255, 0).GetValue(),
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
        ASSERT_EQ(type == dtSpeechBalloon ? 3u : 2u, positions.size());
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
    auto& pixels = options.forTool(DrawingToolType::dtPixelateRectangle);
    pixels.set(OptionId::BLUR, 6.75f);
    pixels.set(OptionId::INVERT, true);
    options.forTool(DrawingToolType::dtStepNumber).set(OptionId::FIRST_NUMBER, 20);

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
    EXPECT_TRUE(EqualOptionValues(legacy.Font, restored.forTool(DrawingToolType::dtText).get<LOGFONT>(OptionId::FONT)));
    const auto& restoredPixels = restored.forTool(DrawingToolType::dtPixelateRectangle);
    EXPECT_EQ(6.75f, restoredPixels.get<float>(OptionId::BLUR));
    EXPECT_TRUE(restoredPixels.get<bool>(OptionId::INVERT));
    EXPECT_EQ(20, restored.forTool(DrawingToolType::dtStepNumber).get<int>(OptionId::FIRST_NUMBER));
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
