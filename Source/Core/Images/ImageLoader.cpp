#include "ImageLoader.h"

#include "Core/Upload/CommonTypes.h"
#include "Core/Utils/IOException.h"
#include "Core/Utils/StringUtils.h"
#include "Func/WinUtils.h"
#include "GdiplusImageReader.h"
#include "HeifImageReader.h"
#include "WebpImageReader.h"

std::unordered_set<std::string> ImageLoader::SupportedImageExtensions
    = { "jpg", "jpeg", "jpe",  "jif",  "jfif", "png",  "bmp", "gif",
        "tif", "tiff", "webp", "heic", "heif", "avif", "emf", "wmf" };

bool ImageLoader::IsImage(LPCTSTR szFileName) {
    if (!szFileName) {
        return false;
    }
    LPCTSTR szExt = WinUtils::GetFileExt(szFileName);
    if (!lstrlen(szExt)) {
        return false;
    }
    CString find = szExt;
    find.MakeLower();
    return ImageLoader::SupportedImageExtensions.find(W2U(find)) != ImageLoader::SupportedImageExtensions.end();
}

bool ImageLoader::IsImage(const std::string& fileName) {
    if (fileName.empty()) {
        return false;
    }
    std::string ext = IuCoreUtils::ExtractFileExt(fileName);
    if (ext.empty()) {
        return false;
    }
    ext = IuStringUtils::ToLower(ext);
    return ImageLoader::SupportedImageExtensions.find(ext) != ImageLoader::SupportedImageExtensions.end();
}

std::unique_ptr<GdiPlusImage> ImageLoader::loadFromFile(const wchar_t* fileName, ImageFrameMode frameMode) {
    if (!fileName) {
        throw IOException("Missing image file name");
    }
    FILE* f = _wfopen(fileName, L"rb");
    if (!f) {
        throw IOException("Cannot open file " + W2U(fileName) + " for reading.");
    }
    uint8_t buffer[16];
    const auto bytesRead = fread(buffer, 1, sizeof(buffer), f);
    fclose(f);
    ImageFormat format = getImageFormatFromData(buffer, bytesRead);
    auto reader = createReaderForFormat(format, frameMode);
    return reader->readFromFile(fileName);
}

std::unique_ptr<GdiPlusImage> ImageLoader::loadFromMemory(uint8_t* data, size_t size, ImageFrameMode frameMode) {
    if (!data || !size) {
        throw IOException("Empty image data");
    }
    ImageFormat format = getImageFormatFromData(data, size);
    auto reader = createReaderForFormat(format, frameMode);
    return reader->readFromMemory(data, size);
}

std::unique_ptr<GdiPlusImage> ImageLoader::loadFromResource(HINSTANCE hInstance, LPCTSTR szResName, LPCTSTR szResType,
                                                            ImageFrameMode frameMode) {
    HRSRC resource = FindResource(hInstance, szResName, szResType);
    if (!resource) {
        throw IOException("Cannot find image resource");
    }
    HGLOBAL handle = LoadResource(hInstance, resource);
    if (!handle) {
        throw IOException("Cannot load image resource");
    }
    auto* data = static_cast<uint8_t*>(LockResource(handle));
    if (!data) {
        throw IOException("Cannot access image resource");
    }
    return loadFromMemory(data, SizeofResource(hInstance, resource), frameMode);
}

ImageFormat ImageLoader::getImageFormatFromData(uint8_t* data, size_t size) {
    if (size < 12) {
        return ImageFormat::Unknown;
    }
    if (HeifImageReader::canRead(data, size)) {
        return ImageFormat::Heif;
    }
    if (data[0] == 'R' && data[1] == 'I' && data[2] == 'F' && data[3] == 'F' && data[8] == 'W' && data[9] == 'E'
        && data[10] == 'B' && data[11] == 'P') {
        return ImageFormat::WebP;
    }
    return ImageFormat::Unknown;
}

std::unique_ptr<AbstractImageReader> ImageLoader::createReaderForFormat(ImageFormat format, ImageFrameMode frameMode) {
    if (format == ImageFormat::Heif) {
        return std::make_unique<HeifImageReader>(frameMode);
    }
    if (format == ImageFormat::WebP) {
        return std::make_unique<WebpImageReader>(frameMode);
    }
    return std::make_unique<GdiplusImageReader>(frameMode);
}
