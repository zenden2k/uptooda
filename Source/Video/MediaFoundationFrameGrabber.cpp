// Based on code from
// https://github.com/microsoft/Windows-classic-samples/tree/main/Samples/Win7Samples/multimedia/mediafoundation/VideoThumbnail
// Copyright (c) Microsoft Corporation. All rights reserved.

#include "MediaFoundationFrameGrabber.h"

// Direct2D
#include <D2d1.h>
#include <D2d1helper.h>

// Misc
#include <strsafe.h>
#include <assert.h>
#include <propvarutil.h>

#include <comdef.h>

#include "Core/Utils/CoreUtils.h"
#include "Core/CommonDefs.h"

#pragma warning(disable:4127)  // Disable warning C4127: conditional expression is constant

class MFVideoFrame : public AbstractVideoFrame {
public:
    MFVideoFrame(unsigned char* data, unsigned int dataSize, int64_t time, int width, int height,
                 double pixelAspectRatio) {
        time_ = time;
        data_ = data;
        dataSize_ = dataSize;
        width_ = width;
        height_ = height;
        setPixelAspectRatio(pixelAspectRatio);
        img_ = std::unique_ptr<AbstractImage>(AbstractImage::createImage());
        if (!img_) {
            return;
        }
        if (!img_->loadFromRawData(AbstractImage::dfRGB32bpp, width_, height_, data_, dataSize_,
                                   reinterpret_cast<void*>(static_cast<INT_PTR>(width_ * 4)))
            || !correctImageAspectRatio(*img_)) {
            img_.reset();
        }
    }

    ~MFVideoFrame() override {
    }

    bool saveToFile(const std::string& fileName) const override {
        return img_ && img_->saveToFile(fileName);
    }

    std::unique_ptr<AbstractImage> toImage() const override {
        return std::move(img_);
    }

protected:
    unsigned char* data_;
    unsigned int dataSize_;
    mutable std::unique_ptr<AbstractImage> img_;
    DISALLOW_COPY_AND_ASSIGN(MFVideoFrame);
};

MediaFoundationFrameGrabber::MediaFoundationFrameGrabber()
    : initializer_(COM_MULTI_THREADED)
{
    //if (initializer_.isCOMInitialized()) {
        
    //}
    ZeroMemory(&format_, sizeof(format_));
}

bool MediaFoundationFrameGrabber::open(const std::string& fileName)
{
    HRESULT hr = S_OK;

    CComPtr<IMFAttributes> pAttributes;

    SafeRelease(&sourceReader_);
    currentFrame_.reset();
    seekTime_ = 0;

    // Configure the source reader to perform video processing.
    //
    // This includes:
    //   - YUV to RGB-32
    //   - Software deinterlace

    hr = MFCreateAttributes(&pAttributes, 1);
    if (FAILED(hr)) {
        _com_error comError(hr);
        LOG(WARNING) << "MFCreateAttributes failed." << comError.ErrorMessage();
        return false;
    }

    hr = pAttributes->SetUINT32(MF_SOURCE_READER_ENABLE_VIDEO_PROCESSING, TRUE);
    
    // Create the source reader from the URL.
    hr = MFCreateSourceReaderFromURL(IuCoreUtils::Utf8ToWstring(fileName).c_str(), pAttributes, &sourceReader_);
    if (FAILED(hr)) {
        _com_error comError(hr);
        LOG(WARNING) << "MFCreateSourceReaderFromURL failed." << std::endl << comError.ErrorMessage();
        return false;
    }

    // Attempt to find a video stream.
    hr = selectVideoStream();

    if (FAILED(hr)) {
        _com_error comError(hr);
        LOG(WARNING) << "SelectVideoStream failed." << std::endl << comError.ErrorMessage();
        return false;
    }

    LONGLONG hnsDuration = 0;
    LONGLONG hnsRangeStart = 0;
    LONGLONG hnsRangeEnd = 0;
    LONGLONG hnsIncrement = 0;
    hr = getDuration(&hnsDuration);

    if (SUCCEEDED(hr)) {
        duration_ = hnsDuration;
    } else {
        _com_error comError(hr);
        LOG(WARNING) << "getDuration failed." << std::endl << comError.ErrorMessage();
    }

    return true;
}

bool MediaFoundationFrameGrabber::seek(int64_t time) {
    currentFrame_.reset();
    seekTime_ = time;
    BOOL canSeekSource = FALSE;
    if (FAILED(canSeek(&canSeekSource)) || !canSeekSource) {
        return false;
    }

    PROPVARIANT var;
    PropVariantInit(&var);
    var.vt = VT_I8;
    var.hVal.QuadPart = time;
    return SUCCEEDED(sourceReader_->SetCurrentPosition(GUID_NULL, var));
}

AbstractVideoFrame* MediaFoundationFrameGrabber::grabCurrentFrame() {
    HRESULT hr = S_OK;
    BYTE* pBitmapData = NULL; // Bitmap data
    DWORD cbBitmapData = 0; // Size of data, in bytes
    LONGLONG sampleTime = 0;

    CComPtr<IMFMediaBuffer> pBuffer;
    CComPtr<IMFSample> pSample;

    // The source reader typically lands on the previous keyframe.
    for (;;) {
        CComPtr<IMFSample> sample;
        DWORD flags = 0;
        LONGLONG timestamp = 0;
        hr = sourceReader_->ReadSample(MF_SOURCE_READER_FIRST_VIDEO_STREAM, 0, nullptr, &flags, &timestamp, &sample);
        if (FAILED(hr)) {
            return nullptr;
        }

        if (flags & (MF_SOURCE_READERF_CURRENTMEDIATYPECHANGED | MF_SOURCE_READERF_NATIVEMEDIATYPECHANGED)) {
            if (FAILED(getVideoFormat(&format_))) {
                return nullptr;
            }
            pSample.Release();
        }

        if (sample) {
            pSample = std::move(sample);
            sampleTime = timestamp;
            if (seekToKeyFrame_ || sampleTime >= seekTime_) {
                break;
            }
        }

        if (flags & MF_SOURCE_READERF_ENDOFSTREAM) {
            break;
        }
    }

    if (pSample) {
        UINT32 pitch = 4 * format_.imageWidthPels;

        // Get the bitmap data from the sample, and use it to create a
        // Direct2D bitmap object. Then use the Direct2D bitmap to
        // initialize the sprite.

        hr = pSample->ConvertToContiguousBuffer(&pBuffer);

        if (FAILED(hr)) {
            goto done;
        }

        hr = pBuffer->Lock(&pBitmapData, NULL, &cbBitmapData);

        if (FAILED(hr)) {
            goto done;
        }

        assert(cbBitmapData == (pitch * format_.imageHeightPels));
        if (cbBitmapData == pitch * format_.imageHeightPels) {
            LONGLONG time = sampleTime / 10000000;
            const double pixelAspectRatio = correctAspectRatio_ ? format_.PixelAspectRatio : 1.0;
            currentFrame_ = std::make_unique<MFVideoFrame>(pBitmapData, cbBitmapData, time, format_.imageWidthPels,
                                                           format_.imageHeightPels, pixelAspectRatio);
        }    
    } else {
        hr = MF_E_END_OF_STREAM;
    }

done:

    if (pBitmapData) {
        pBuffer->Unlock();
    }
    return currentFrame_.get();
}

int64_t MediaFoundationFrameGrabber::duration() {
    return duration_;
}

//-------------------------------------------------------------------
// GetDuration: Finds the duration of the current video file.
//-------------------------------------------------------------------

HRESULT MediaFoundationFrameGrabber::getDuration(LONGLONG *phnsDuration)
{
    PROPVARIANT var;
    PropVariantInit(&var);

    HRESULT hr = S_OK;

    if (sourceReader_ == NULL)
    {
        return MF_E_NOT_INITIALIZED;
    }
    
    hr = sourceReader_->GetPresentationAttribute( 
        (DWORD)MF_SOURCE_READER_MEDIASOURCE, 
        MF_PD_DURATION, 
        &var 
        );

    if (SUCCEEDED(hr))
    {
        assert(var.vt == VT_UI8);
        *phnsDuration = var.hVal.QuadPart;
    }

    PropVariantClear(&var);

    return hr; 
}



//-------------------------------------------------------------------
// CanSeek: Queries whether the current video file is seekable.
//-------------------------------------------------------------------

HRESULT MediaFoundationFrameGrabber::canSeek(BOOL *pbCanSeek)
{
    HRESULT hr = S_OK;

    ULONG flags = 0;

    PROPVARIANT var;
    PropVariantInit(&var);

    if (sourceReader_ == NULL)
    {
        return MF_E_NOT_INITIALIZED;
    }

    *pbCanSeek = FALSE;

    hr = sourceReader_->GetPresentationAttribute(
        (DWORD)MF_SOURCE_READER_MEDIASOURCE,
        MF_SOURCE_READER_MEDIASOURCE_CHARACTERISTICS,
        &var
        );

    if (SUCCEEDED(hr))
    {
        hr = PropVariantToUInt32(var, &flags);
    }

    if (SUCCEEDED(hr))
    {
        // If the source has slow seeking, we will treat it as
        // not supporting seeking. 

        if ((flags & MFMEDIASOURCE_CAN_SEEK) && 
            !(flags & MFMEDIASOURCE_HAS_SLOW_SEEK))
        {
            *pbCanSeek = TRUE;
        }
    }

    return hr;
}

//-------------------------------------------------------------------
// SelectVideoStream
//
// Finds the first video stream and sets the format to RGB32.
//-------------------------------------------------------------------

HRESULT MediaFoundationFrameGrabber::selectVideoStream()
{
    HRESULT hr = S_OK;

    CComPtr<IMFMediaType> pType;

    // Configure the source reader to give us progressive RGB32 frames.
    // The source reader will load the decoder if needed.

    hr = MFCreateMediaType(&pType);

    if (SUCCEEDED(hr))
    {
        hr = pType->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video);
    }

    if (SUCCEEDED(hr))
    {
        hr = pType->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_RGB32);
    }


    if (SUCCEEDED(hr))
    {
        hr = sourceReader_->SetCurrentMediaType(
            (DWORD)MF_SOURCE_READER_FIRST_VIDEO_STREAM, 
            NULL,
            pType
            );
    }

    // Ensure the stream is selected.
    if (SUCCEEDED(hr))
    {
        hr = sourceReader_->SetStreamSelection(
            (DWORD)MF_SOURCE_READER_FIRST_VIDEO_STREAM, 
            TRUE
            );
    }

    if (SUCCEEDED(hr))
    {
        hr = getVideoFormat(&format_);
    }

    return hr;
}


//-------------------------------------------------------------------
// GetVideoFormat
// 
// Gets format information for the video stream.
//
// iStream: Stream index.
// pFormat: Receives the format information.
//-------------------------------------------------------------------

HRESULT MediaFoundationFrameGrabber::getVideoFormat(FormatInfo *pFormat)
{
    HRESULT hr = S_OK;
    UINT32  width = 0, height = 0;
    LONG lStride = 0;
    UINT32 parNumerator = 0, parDenominator = 0;

    FormatInfo& format = *pFormat;

    GUID subtype = { 0 };

    IMFMediaType *pType = NULL;

    // Get the media type from the stream.
    hr = sourceReader_->GetCurrentMediaType(
        (DWORD)MF_SOURCE_READER_FIRST_VIDEO_STREAM, 
        &pType
        );
    
    if (FAILED(hr)) { goto done; }

    // Make sure it is a video format.
    hr = pType->GetGUID(MF_MT_SUBTYPE, &subtype);
    if (subtype != MFVideoFormat_RGB32)
    {
        hr = E_UNEXPECTED;
        goto done;
    }

    // Get the width and height
    hr = MFGetAttributeSize(pType, MF_MT_FRAME_SIZE, &width, &height);

    if (FAILED(hr)) { goto done; }

    // Get the stride to find out if the bitmap is top-down or bottom-up.
    lStride = (LONG)MFGetAttributeUINT32(pType, MF_MT_DEFAULT_STRIDE, 1);

    format.bTopDown = (lStride > 0);

    if (FAILED(MFGetAttributeRatio(pType, MF_MT_PIXEL_ASPECT_RATIO, &parNumerator, &parDenominator)) || !parNumerator
        || !parDenominator) {
        CComPtr<IMFMediaType> nativeType;
        UINT32 nativeWidth = 0, nativeHeight = 0;
        parNumerator = parDenominator = 0;
        // File sources generally expose a single native type for the stream.
        if (SUCCEEDED(sourceReader_->GetNativeMediaType(MF_SOURCE_READER_FIRST_VIDEO_STREAM, 0, &nativeType))
            && SUCCEEDED(MFGetAttributeSize(nativeType, MF_MT_FRAME_SIZE, &nativeWidth, &nativeHeight))
            && nativeWidth == width && nativeHeight == height) {
            MFGetAttributeRatio(nativeType, MF_MT_PIXEL_ASPECT_RATIO, &parNumerator, &parDenominator);
        }
    }

    format.PixelAspectRatio = parNumerator && parDenominator ? static_cast<double>(parNumerator) / parDenominator : 1.0;
    format.imageWidthPels = width;
    format.imageHeightPels = height;

done:
    SafeRelease(&pType);

    return hr;
}

MediaFoundationInitializer::MediaFoundationInitializer() {
    // Initialize Media Foundation.
    HRESULT hr = MFStartup(MF_VERSION);
    if (FAILED(hr)) {
        _com_error comError(hr);
        LOG(ERROR) << "MFStartup failed." << std::endl << comError.ErrorMessage();
    }
}

MediaFoundationInitializer::~MediaFoundationInitializer() {
    MFShutdown();
}
