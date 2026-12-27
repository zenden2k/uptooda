#include "ImageGenerator.h"

#include <cmath>

#ifdef IU_ENABLE_MEDIAINFO
#include "MediaInfoHelper.h"
#endif
#include "3rdpart/GdiPlusH.h"
#include "Core/Images/Utils.h"
#include "Core/ServiceLocator.h"
#include "Core/Settings/WtlGuiSettings.h"
#include "Core/i18n/Translator.h"

ImageGeneratorTask::ImageGeneratorTask(std::vector<FileItem> files, int maxWidth, int maxHeight, CString mediaFile) :
    files_(std::move(files)), maxWidth_(maxWidth), maxHeight_(maxHeight), mediaFile_(mediaFile) {
}

BackgroundTaskResult ImageGeneratorTask::doJob() {
    using namespace Gdiplus;
    WtlGuiSettings& Settings = *ServiceLocator::instance()->settings<WtlGuiSettings>();

    size_t n = files_.size();
    int ncols = std::min<int>(Settings.VideoSettings.Columns, n);
    if (ncols <= 0) {
        ncols = 1;
    }
    int nstrings = n / ncols + ((n % ncols) ? 1 : 0);
    int maxwidth = maxWidth_;
    int maxheight = maxHeight_;
    int gapwidth = Settings.VideoSettings.GapWidth;
    int gapheight = Settings.VideoSettings.GapHeight;
    const int needwidth = Settings.VideoSettings.MosaicWidth;
    const int64_t calculatedTileWidth = VideoSettingsStruct::tileWidthForMosaicWidth(ncols, needwidth, gapwidth);
    if (gapwidth < 0 || calculatedTileWidth <= 0 || calculatedTileWidth > needwidth) {
        LOG(ERROR) << "Mosaic width is too small for the selected number of columns and horizontal gap";
        return BackgroundTaskResult::Failed;
    }
    const int tilewidth = static_cast<int>(calculatedTileWidth);
    const int leftMargin = gapwidth + (needwidth - gapwidth - ncols * (tilewidth + gapwidth)) / 2;
    int tileheight = static_cast<int>(((float)tilewidth) / ((float)maxwidth) * ((float)maxheight));
    int infoHeight = 0;
#ifdef IU_ENABLE_MEDIAINFO
    CString report;
    const int infoWidth = needwidth - 2 * gapwidth;
    std::unique_ptr<Font> mediaInfoFont;
    StringFormat mediaInfoFormat;
    mediaInfoFormat.SetTrimming(StringTrimmingNone);
    if (Settings.VideoSettings.ShowMediaInfo && infoWidth > 0) {
        CString fullInfo;
        onProgress(this, -1, -1, _("Getting file information..."));
        MediaInfoHelper::GetMediaFileInfo(mediaFile_, report, fullInfo, Settings.MediaInfoSettings.EnableLocalization);
        Bitmap bm(100, 100, PixelFormat32bppARGB);
        Graphics g1(&bm);

        mediaInfoFont = ImageUtils::StringToGdiplusFont(Settings.VideoSettings.Font);
        g1.SetPageUnit(UnitPixel);
        g1.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
        RectF textRect;
        g1.MeasureString(report, -1, mediaInfoFont.get(), RectF(0, 0, float(infoWidth), 0), &mediaInfoFormat,
                         &textRect);
        infoHeight = static_cast<int>(std::ceil(textRect.Height));
    }
#endif

    onProgress(this, 0, n, _("Generating image..."));
    infoHeight += gapheight;
    int needheight = gapheight + nstrings * (tileheight + gapheight) + infoHeight;

    // Graphics g(wnd_, true);
    Bitmap BackBuffer(needwidth, needheight, PixelFormat32bppARGB);
    Graphics gr(&BackBuffer);
    Rect r(0, 0, needwidth, needheight);
    gr.Clear(Color(255, 180, 180, 180));
    LinearGradientBrush br(r, Color(255, 224, 224, 224), Color(255, 243, 243, 243), LinearGradientModeBackwardDiagonal);
    gr.FillRectangle(&br, r);
    int x, y;
    Pen Framepen(Color(90, 90, 90));

    Font font(L"Tahoma", 14, FontStyleBold, UnitPixel);
    Color ColorText(140, 255, 255, 255);
    Color ColorStroke(120, 0, 0, 0);

    for (size_t i = 0; i < n; i++) {
        if (isCanceled()) {
            return BackgroundTaskResult::Canceled;
        }
        Image bm(files_[i].fileName);
        if (bm.GetLastStatus() != Gdiplus::Ok) {
            LOG(ERROR) << "Failed to load image " << files_[i].fileName;
        }
        x = leftMargin + (i % ncols) * (tilewidth + gapwidth);
        y = infoHeight + (infoHeight ? gapheight : 0) + ((i / ncols)) * (tileheight + gapheight);
        // ThumbsView.GetItemText(i, 0, buf, 256);
        CString buf = files_[i].title;
        gr.DrawImage(&bm, (int)(x /*(tilewidth-newwidth)/2*/), (int)y, (int)tilewidth, (int)tileheight);
        ImageUtils::DrawStrokedText(gr, buf, RectF(float(x), float(y), float(tilewidth), float(tileheight)), font,
                                    ColorText, ColorStroke, 3, 3);
        gr.DrawRectangle(&Framepen, Rect(x /*(tilewidth-newwidth)/2*/, (int)y, (int)tilewidth, (int)tileheight));

        onProgress(this, i + 1, n, _("Generating image..."));
    }

#ifdef IU_ENABLE_MEDIAINFO
    if (mediaInfoFont && infoHeight > gapheight) {
        gr.SetPageUnit(UnitPixel);
        gr.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
        SolidBrush textBrush(MYRGB(255, Settings.VideoSettings.TextColor));
        RectF textBounds(float(gapwidth), float(gapheight), float(infoWidth), float(infoHeight - gapheight));
        gr.DrawString(report, -1, mediaInfoFont.get(), textBounds, &mediaInfoFormat, &textBrush);
    }
#endif
    if (isCanceled()) {
        return BackgroundTaskResult::Canceled;
    }

    onProgress(this, -1, -1, _("Saving image..."));

    try {
        ImageUtils::MySaveImage(&BackBuffer, _T("grab_custom"), outFileName_, ImageUtils::sifPNG, 100);
        return BackgroundTaskResult::Success;
    }
    catch (const std::exception& ex) {
        LOG(ERROR) << ex.what();
    }
    return BackgroundTaskResult::Failed;
}

CString ImageGeneratorTask::outFileName() const {
    return outFileName_;
}
