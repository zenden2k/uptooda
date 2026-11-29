#include "DirectShowUtil.h"

#include "Core/3rdpart/dxerr.h"
#include "Core/Utils/CoreUtils.h"
#if defined(IU_ENABLE_FFMPEG) && !defined(IU_FFMPEG_STANDALONE)
#include "AvcodecFrameGrabber.h"
#endif

namespace DirectShowUtil {

HRESULT GetPin(IBaseFilter* pFilter, PIN_DIRECTION dirrequired, int iNum, IPin** ppPin) {
    IEnumPins* pEnum;
    *ppPin = nullptr;

    HRESULT hr = pFilter->EnumPins(&pEnum);
    if (FAILED(hr))
        return hr;

    ULONG ulFound;
    IPin* pPin;
    hr = E_FAIL;

    while (S_OK == pEnum->Next(1, &pPin, &ulFound)) {
        auto pindir = static_cast<PIN_DIRECTION>(3);

        pPin->QueryDirection(&pindir);
        if (pindir == dirrequired) {
            if (iNum == 0) {
                *ppPin = pPin; // Return the pin's interface
                hr = S_OK; // Found requested pin, so clear error
                break;
            }
            iNum--;
        }

        pPin->Release();
    }

    pEnum->Release();

    return hr;
}

CComPtr<IPin> GetInPin(IBaseFilter* pFilter, int nPin) {
    CComPtr<IPin> pComPin;
    GetPin(pFilter, PINDIR_INPUT, nPin, &pComPin);
    return pComPin;
}

CComPtr<IPin> GetOutPin(IBaseFilter* pFilter, int nPin) {
    CComPtr<IPin> pComPin;
    GetPin(pFilter, PINDIR_OUTPUT, nPin, &pComPin);
    return pComPin;
}

std::optional<double> GetDisplayAspectRatio(const AM_MEDIA_TYPE& mediaType) {
    // MPEG2VIDEOINFO starts with a VIDEOINFOHEADER2.
    if ((mediaType.formattype != FORMAT_VideoInfo2 && mediaType.formattype != FORMAT_MPEG2Video)
        || mediaType.cbFormat < sizeof(VIDEOINFOHEADER2) || !mediaType.pbFormat) {
        return std::nullopt;
    }

    const auto& info = *reinterpret_cast<const VIDEOINFOHEADER2*>(mediaType.pbFormat);
    if (!info.dwPictAspectRatioX || !info.dwPictAspectRatioY) {
        return std::nullopt;
    }
    return static_cast<double>(info.dwPictAspectRatioX) / info.dwPictAspectRatioY;
}

static std::optional<double> GetUpstreamDisplayAspectRatio(IPin* inputPin) {
    CMediaType mediaType;
    if (FAILED(inputPin->ConnectionMediaType(&mediaType))
        || (mediaType.majortype != MEDIATYPE_Video && mediaType.formattype != FORMAT_MPEG2Video)) {
        return std::nullopt;
    }
    if (auto ratio = GetDisplayAspectRatio(mediaType)) {
        return ratio;
    }

    // Filters can strip aspect ratio metadata when converting to VIDEOINFOHEADER.
    CComPtr<IPin> upstreamPin;
    PIN_INFO pinInfo { };
    if (FAILED(inputPin->ConnectedTo(&upstreamPin)) || FAILED(upstreamPin->QueryPinInfo(&pinInfo))) {
        return std::nullopt;
    }
    CComPtr<IBaseFilter> filter;
    filter.Attach(pinInfo.pFilter);
    CComPtr<IEnumPins> pins;
    if (!filter || FAILED(filter->EnumPins(&pins))) {
        return std::nullopt;
    }
    for (CComPtr<IPin> pin; pins->Next(1, &pin, nullptr) == S_OK; pin.Release()) {
        PIN_DIRECTION direction;
        if (SUCCEEDED(pin->QueryDirection(&direction)) && direction == PINDIR_INPUT) {
            if (auto ratio = GetUpstreamDisplayAspectRatio(pin)) {
                return ratio;
            }
        }
    }
    return std::nullopt;
}

std::optional<double> GetSourceDisplayAspectRatio(IPin* inputPin, const std::string& fileName) {
    auto ratio = GetUpstreamDisplayAspectRatio(inputPin);
#if defined(IU_ENABLE_FFMPEG) && !defined(IU_FFMPEG_STANDALONE)
    if (!ratio) {
        ratio = AvcodecFrameGrabber::probeDisplayAspectRatio(fileName);
    }
#endif
    return ratio;
}

GUID GuidFromString(const CString& guidStr) {
    GUID res = GUID_NULL;
    CLSIDFromString(guidStr, &res);
    return res;
}

CComPtr<IBaseFilter> FindFilterByClassID(IGraphBuilder* graphBuilder, GUID classID) {
    CComPtr<IBaseFilter> filterFound;

    CComPtr<IEnumFilters> ienumFilt;
    HRESULT hr = graphBuilder->EnumFilters(&ienumFilt);
    if (SUCCEEDED(hr) && ienumFilt) {
        ULONG iFetched;
        IBaseFilter* filter;

        do {
            hr = ienumFilt->Next(1, &filter, &iFetched);
            if (SUCCEEDED(hr) && iFetched == 1) {
                GUID filterGuid;
                HRESULT hr2 = filter->GetClassID(&filterGuid);

                if (filterGuid == classID) {
                    filterFound.Attach(filter);
                    return filterFound;
                }
                filter->Release();
                filter = nullptr;
            }
        }
        while (iFetched == 1 && SUCCEEDED(hr));
    }

    return filterFound;
}

HRESULT SaveGraphFile(IGraphBuilder* pGraph, WCHAR* wszPath) {
    const WCHAR wszStreamName[] = L"ActiveMovieGraph";
    HRESULT hr;

    IStorage* pStorage = nullptr;
    hr = StgCreateDocfile(wszPath, STGM_CREATE | STGM_TRANSACTED | STGM_READWRITE | STGM_SHARE_EXCLUSIVE, 0, &pStorage);
    if (FAILED(hr)) {
        return hr;
    }

    IStream* pStream;
    hr = pStorage->CreateStream(
        wszStreamName,
        STGM_WRITE | STGM_CREATE | STGM_SHARE_EXCLUSIVE,
        0, 0, &pStream);
    if (FAILED(hr)) {
        pStorage->Release();
        return hr;
    }

    IPersistStream* pPersist = nullptr;
    pGraph->QueryInterface(IID_IPersistStream, reinterpret_cast<void**>(&pPersist));
    hr = pPersist->Save(pStream, TRUE);
    pStream->Release();
    pPersist->Release();
    if (SUCCEEDED(hr)) {
        hr = pStorage->Commit(STGC_DEFAULT);
    }
    pStorage->Release();
    return hr;
}

std::string GetMessageForHresult(HRESULT hr) {
    CString cs;
    WCHAR descr[1024] = L"";
    DXGetErrorDescriptionW(hr, descr, ARRAY_SIZE(descr));
    cs.Format(_T("\r\nError 0x%08x: %s\r\n%s"), hr, DXGetErrorStringW(hr), descr);
    return W2U(cs);
}

}
