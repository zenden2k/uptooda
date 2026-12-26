#include "WebpImageReader.h"

#include <cstring>
#include <limits>

#include <webp/decode.h>
#include <webp/demux.h>

#include "Utils.h"

using namespace Gdiplus;

namespace {

std::unique_ptr<Bitmap> CopyBgraBitmap(const uint8_t* data, int width, int height) {
    auto bitmap = std::make_unique<Bitmap>(width, height, PixelFormat32bppARGB);
    BitmapData dstData;
    Rect rect(0, 0, width, height);
    if (bitmap->LockBits(&rect, ImageLockModeWrite, PixelFormat32bppARGB, &dstData) != Ok) {
        return { };
    }
    const auto rowSize = static_cast<size_t>(width) * 4;
    for (int y = 0; y < height; ++y) {
        auto* dstRow = static_cast<uint8_t*>(dstData.Scan0) + static_cast<ptrdiff_t>(y) * dstData.Stride;
        std::memcpy(dstRow, data + y * rowSize, rowSize);
    }
    bitmap->UnlockBits(&dstData);
    return bitmap;
}

} // namespace

std::unique_ptr<GdiPlusImage> WebpImageReader::readFromFile(const wchar_t* fileName) {
    auto [data, size] = ImageUtils::ExUtilReadFile(fileName);
    return readFromMemory(data.get(), size);
}

std::unique_ptr<GdiPlusImage> WebpImageReader::readFromMemory(uint8_t* data, size_t size) {
    WebPBitstreamFeatures features;
    if (WebPGetFeatures(data, size, &features) != VP8_STATUS_OK) {
        throw IOException("Could not read WebP image features");
    }

    if (features.has_animation) {
        return readAnimation(data, size);
    }

    std::unique_ptr<uint8_t, decltype(&WebPFree)> pixels(WebPDecodeBGRA(data, size, nullptr, nullptr), WebPFree);
    auto bitmap = pixels ? CopyBgraBitmap(pixels.get(), features.width, features.height) : nullptr;
    if (!bitmap) {
        throw IOException("Could not decode WebP image");
    }
    auto result = std::make_unique<GdiPlusImage>();
    result->appendFrame(std::move(bitmap), 0);
    result->setSrcFormat("webp");
    return result;
}

std::unique_ptr<GdiPlusImage> WebpImageReader::readAnimation(const uint8_t* data, size_t size) {
    WebPAnimDecoderOptions options;
    if (!WebPAnimDecoderOptionsInit(&options)) {
        throw IOException("Could not initialize WebP animation options");
    }
    options.color_mode = MODE_BGRA;
    const WebPData webpData { data, size };
    std::unique_ptr<WebPAnimDecoder, decltype(&WebPAnimDecoderDelete)> decoder(WebPAnimDecoderNew(&webpData, &options),
                                                                               WebPAnimDecoderDelete);
    WebPAnimInfo info;
    if (!decoder || !WebPAnimDecoderGetInfo(decoder.get(), &info) || info.frame_count == 0) {
        throw IOException("Could not read WebP animation");
    }

    auto result = std::make_unique<GdiPlusImage>();
    const auto frameCount = frameMode_ == ImageFrameMode::ALL_FRAMES ? info.frame_count : 1;
    int previousTimestamp = 0;
    for (uint32_t index = 0; index < frameCount; ++index) {
        uint8_t* pixels;
        int timestamp;
        if (!WebPAnimDecoderGetNext(decoder.get(), &pixels, &timestamp) || timestamp < previousTimestamp) {
            throw IOException("Could not decode WebP animation frame");
        }
        auto bitmap = CopyBgraBitmap(pixels, info.canvas_width, info.canvas_height);
        if (!bitmap) {
            throw IOException("Could not create a bitmap from the WebP animation frame");
        }
        result->appendFrame(std::move(bitmap), timestamp - previousTimestamp);
        previousTimestamp = timestamp;
    }
    result->setSrcMultiFrame(true);
    result->setSrcFormat("webp");
    return result;
}

std::unique_ptr<GdiPlusImage> WebpImageReader::readFromStream(IStream* stream) {
    LARGE_INTEGER start { };
    if (!stream || FAILED(stream->Seek(start, STREAM_SEEK_SET, nullptr))) {
        throw IOException("Cannot rewind image stream");
    }
    STATSTG stats;
    if (FAILED(stream->Stat(&stats, STATFLAG_NONAME))) {
        throw IOException("Cannot determine image stream size");
    }
    if (stats.cbSize.QuadPart > std::numeric_limits<ULONG>::max()) {
        throw IOException("WebP stream is too large");
    }
    const auto size = static_cast<ULONG>(stats.cbSize.QuadPart);
    try {
        auto buffer = std::make_unique<uint8_t[]>(size);
        ULONG bytesRead;
        if (FAILED(stream->Read(buffer.get(), size, &bytesRead)) || bytesRead != size) {
            throw IOException("Failed to read WebP stream");
        }
        return readFromMemory(buffer.get(), size);
    }
    catch (const std::bad_alloc&) {
        throw IOException("Could not allocate memory for WebP image");
    }
}
