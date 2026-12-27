#include <gtest/gtest.h>

#include "Func/GdiPlusInitializer.h"
#include "ImageEditor/DrawingTools/MarkerStroke.h"

namespace ImageEditor {
namespace {
using namespace Gdiplus;

class MarkerStrokeTest : public ::testing::Test {
    GdiPlusInitializer init_;
};

Color PixelAt(Bitmap& bitmap, int x, int y) {
    Color color;
    EXPECT_EQ(Ok, bitmap.GetPixel(x, y, &color));
    return color;
}

TEST_F(MarkerStrokeTest, HighlightsLightDarkColoredAndTransparentPixels) {
    Bitmap bitmap(40, 16, PixelFormat32bppARGB);
    Graphics graphics(&bitmap);
    MarkerStroke stroke(Color(255, 255, 0), 6);
    stroke.addPoint(3, 8);
    stroke.addPoint(36, 8);
    for (Color background : { Color(255, 255, 255), Color(0, 0, 0), Color(25, 87, 190) }) {
        graphics.Clear(background);
        stroke.draw(graphics);
        const auto result = PixelAt(bitmap, 20, 8);
        EXPECT_EQ(255, result.GetA());
        EXPECT_NEAR(102 + background.GetR() * 0.6, result.GetR(), 1);
        EXPECT_NEAR(102 + background.GetG() * 0.6, result.GetG(), 1);
        EXPECT_NEAR(background.GetB() * 0.6, result.GetB(), 1);
    }
    graphics.Clear(Color::Transparent);
    stroke.draw(graphics);
    const auto result = PixelAt(bitmap, 20, 8);
    EXPECT_EQ(102, result.GetA());
    EXPECT_EQ(255, result.GetR());
    EXPECT_EQ(255, result.GetG());
    EXPECT_EQ(0, result.GetB());

    graphics.Clear(Color(128, 0, 0, 255));
    stroke.draw(graphics);
    const auto blended = PixelAt(bitmap, 20, 8);
    EXPECT_NEAR(179, blended.GetA(), 1);
    EXPECT_NEAR(146, blended.GetR(), 1);
    EXPECT_NEAR(146, blended.GetG(), 1);
    EXPECT_NEAR(109, blended.GetB(), 1);
}

TEST_F(MarkerStrokeTest, SmoothsDiagonalAndDoesNotBuildUpAtCrossings) {
    Bitmap bitmap(48, 48, PixelFormat32bppARGB);
    Graphics graphics(&bitmap);
    graphics.Clear(Color::Transparent);
    MarkerStroke stroke(Color::Red, 7);
    stroke.addPoint(4, 4);
    stroke.addPoint(40, 40);
    stroke.addPoint(40, 4);
    stroke.addPoint(4, 40);
    stroke.draw(graphics);
    const auto center = PixelAt(bitmap, 22, 22).GetA();
    EXPECT_EQ(102, center);
    EXPECT_EQ(center, PixelAt(bitmap, 12, 12).GetA());
    bool partial = false;
    for (int y = 4; y <= 20; ++y) {
        const auto alpha = PixelAt(bitmap, 12, y).GetA();
        partial |= alpha > 0 && alpha < center;
    }
    EXPECT_TRUE(partial);
}

TEST_F(MarkerStrokeTest, ClipsClicksAndConstrainsHorizontalStrokes) {
    Bitmap bitmap(32, 32, PixelFormat32bppARGB);
    Graphics graphics(&bitmap);
    graphics.Clear(Color::Transparent);
    MarkerStroke dot(Color(128, 255, 0, 0), 1);
    dot.addPoint(0, 0);
    dot.draw(graphics);
    EXPECT_EQ(51, PixelAt(bitmap, 0, 0).GetA());
    EXPECT_EQ(0, PixelAt(bitmap, 1, 0).GetA());

    MarkerStroke stroke(Color::Red, 8);
    stroke.addPoint(0, 10);
    stroke.draw(graphics);
    EXPECT_EQ(102, PixelAt(bitmap, 0, 10).GetA());
    EXPECT_EQ(0, PixelAt(bitmap, 6, 10).GetA());
    graphics.Clear(Color::Transparent);
    stroke.addPoint(40, 30, true);
    stroke.draw(graphics);
    EXPECT_EQ(102, PixelAt(bitmap, 31, 10).GetA());
    EXPECT_EQ(0, PixelAt(bitmap, 31, 25).GetA());
}

TEST_F(MarkerStrokeTest, DirtyRectIncludesAntialiasedCapsAndEdges) {
    Bitmap bitmap(80, 80, PixelFormat32bppARGB);
    Graphics graphics(&bitmap);
    for (int width : { 1, 8, 15, 50 }) {
        graphics.Clear(Color::Transparent);
        MarkerStroke stroke(Color::Red, width);
        stroke.addPoint(52, 48);
        const RECT dirty = stroke.addPoint(27, 30);
        stroke.draw(graphics);
        for (int y = 0; y < 80; ++y) {
            for (int x = 0; x < 80; ++x) {
                if (!PtInRect(&dirty, { x, y })) {
                    ASSERT_EQ(0, PixelAt(bitmap, x, y).GetA());
                }
            }
        }
    }
}
}
}
