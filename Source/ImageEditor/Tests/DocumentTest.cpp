#include <gtest/gtest.h>

#include "Func/GdiPlusInitializer.h"
#include "ImageEditor/Document.h"
#include "ImageEditor/DrawingTools/MarkerStroke.h"

namespace ImageEditor {
namespace {
using namespace Gdiplus;

TEST(DocumentTest, DrawAndUndoAfterCrop) {
    GdiPlusInitializer init;
    Document document(64, 48);
    ASSERT_EQ(Ok, document.getGraphicsObject()->Clear(Color::White));
    document.applyCrop(16, 12, 32, 24);
    ASSERT_EQ(32, document.getWidth());
    ASSERT_EQ(24, document.getHeight());

    document.beginDrawing();
    Pen pen(Color::Red, 4.f);
    ASSERT_EQ(Ok, document.getGraphicsObject()->DrawLine(&pen, 2, 4, 28, 4));
    MarkerStroke marker(Color::Yellow, 6);
    marker.addPoint(2, 16);
    marker.addPoint(28, 16);
    marker.draw(*document.getGraphicsObject());
    AffectedSegments segments;
    segments.markRect(0, 0, 32, 24);
    document.addAffectedSegments(segments);
    document.endDrawing();

    Color pixel;
    ASSERT_EQ(Ok, document.getBitmap()->GetPixel(12, 4, &pixel));
    EXPECT_EQ(Color::Red, pixel.GetValue());
    ASSERT_EQ(Ok, document.getBitmap()->GetPixel(12, 16, &pixel));
    EXPECT_NEAR(153, pixel.GetB(), 1);
    ASSERT_TRUE(document.undo());
    ASSERT_EQ(Ok, document.getBitmap()->GetPixel(12, 4, &pixel));
    EXPECT_EQ(Color::White, pixel.GetValue());
    ASSERT_TRUE(document.undo());
    EXPECT_EQ(64, document.getWidth());
    EXPECT_EQ(48, document.getHeight());
    ASSERT_EQ(Ok, document.getBitmap()->GetPixel(12, 4, &pixel));
    EXPECT_EQ(Color::White, pixel.GetValue());
}
}
}
