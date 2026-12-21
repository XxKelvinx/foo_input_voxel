#include "cover_png.hpp"

#include <jxl/decode.h>
#include <jxl/resizable_parallel_runner.h>

#include <windows.h>
#include <objidl.h>
#include <wincodec.h>

#include <algorithm>
#include <thread>

namespace fiv {

namespace {

constexpr uint32_t kMaxSide = 16384;

bool decode_jxl(const uint8_t* p, size_t n, uint32_t& w, uint32_t& h, std::vector<uint8_t>& rgba, std::string& err) {
    JxlDecoder* dec = JxlDecoderCreate(nullptr);
    void* runner = JxlResizableParallelRunnerCreate(nullptr);
    if (!dec || !runner) {
        if (dec) JxlDecoderDestroy(dec);
        if (runner) JxlResizableParallelRunnerDestroy(runner);
        err = "libjxl: out of memory";
        return false;
    }
    bool ok = JxlDecoderSubscribeEvents(dec, JXL_DEC_BASIC_INFO | JXL_DEC_FULL_IMAGE) == JXL_DEC_SUCCESS
        && JxlDecoderSetParallelRunner(dec, JxlResizableParallelRunner, runner) == JXL_DEC_SUCCESS
        && JxlDecoderSetInput(dec, p, n) == JXL_DEC_SUCCESS;
    JxlDecoderCloseInput(dec);
    const JxlPixelFormat fmt{4, JXL_TYPE_UINT8, JXL_NATIVE_ENDIAN, 0};
    bool done = false;
    while (ok && !done) {
        const JxlDecoderStatus s = JxlDecoderProcessInput(dec);
        if (s == JXL_DEC_BASIC_INFO) {
            JxlBasicInfo bi{};
            ok = JxlDecoderGetBasicInfo(dec, &bi) == JXL_DEC_SUCCESS && bi.xsize && bi.ysize
                && bi.xsize <= kMaxSide && bi.ysize <= kMaxSide;
            if (ok) {
                w = bi.xsize; h = bi.ysize;
                const size_t threads = std::max<size_t>(1, std::thread::hardware_concurrency() > 1 ? std::thread::hardware_concurrency() - 1 : 1);
                JxlResizableParallelRunnerSetThreads(runner, std::min<size_t>(threads, JxlResizableParallelRunnerSuggestThreads(bi.xsize, bi.ysize)));
            }
        } else if (s == JXL_DEC_NEED_IMAGE_OUT_BUFFER) {
            size_t need = 0;
            ok = JxlDecoderImageOutBufferSize(dec, &fmt, &need) == JXL_DEC_SUCCESS && need == size_t(w) * h * 4;
            if (ok) { rgba.resize(need); ok = JxlDecoderSetImageOutBuffer(dec, &fmt, rgba.data(), need) == JXL_DEC_SUCCESS; }
        } else if (s == JXL_DEC_FULL_IMAGE) {
            done = true;     // first frame of an animation is enough
        } else if (s == JXL_DEC_SUCCESS) {
            done = !rgba.empty();
            ok = done;
        } else {
            ok = false;
        }
    }
    JxlResizableParallelRunnerDestroy(runner);
    JxlDecoderDestroy(dec);
    if (!ok) err = "libjxl could not decode the cover";
    return ok;
}

template <class T> struct Com {
    T* p = nullptr;
    ~Com() { if (p) p->Release(); }
    T** operator&() { return &p; }
    T* operator->() const { return p; }
};

bool encode_png(uint32_t w, uint32_t h, const std::vector<uint8_t>& rgba, std::vector<uint8_t>& png, std::string& err) {
    // BGRA for WIC; 24-bit when the picture is opaque (smaller PNG)
    bool opaque = true;
    for (size_t i = 3; i < rgba.size(); i += 4) if (rgba[i] != 255) { opaque = false; break; }
    const unsigned bpp = opaque ? 3 : 4;
    std::vector<uint8_t> px(size_t(w) * h * bpp);
    for (size_t i = 0, o = 0; i < rgba.size(); i += 4, o += bpp) {
        px[o] = rgba[i + 2]; px[o + 1] = rgba[i + 1]; px[o + 2] = rgba[i];
        if (bpp == 4) px[o + 3] = rgba[i + 3];
    }
    WICPixelFormatGUID format = opaque ? GUID_WICPixelFormat24bppBGR : GUID_WICPixelFormat32bppBGRA;

    const HRESULT init = CoInitializeEx(nullptr, COINIT_MULTITHREADED);   // the host thread may already have COM
    bool ok = false;
    {
        Com<IWICImagingFactory> factory;
        Com<IStream> stream;
        Com<IWICBitmapEncoder> encoder;
        Com<IWICBitmapFrameEncode> frame;
        Com<IPropertyBag2> props;
        ok = SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory.p)))
            && SUCCEEDED(CreateStreamOnHGlobal(nullptr, TRUE, &stream))
            && SUCCEEDED(factory->CreateEncoder(GUID_ContainerFormatPng, nullptr, &encoder))
            && SUCCEEDED(encoder->Initialize(stream.p, WICBitmapEncoderNoCache))
            && SUCCEEDED(encoder->CreateNewFrame(&frame, &props))
            && SUCCEEDED(frame->Initialize(props.p))
            && SUCCEEDED(frame->SetSize(w, h))
            && SUCCEEDED(frame->SetPixelFormat(&format))
            && IsEqualGUID(format, opaque ? GUID_WICPixelFormat24bppBGR : GUID_WICPixelFormat32bppBGRA)
            && SUCCEEDED(frame->WritePixels(h, w * bpp, UINT(px.size()), px.data()))
            && SUCCEEDED(frame->Commit())
            && SUCCEEDED(encoder->Commit());
        if (ok) {
            HGLOBAL mem = nullptr;
            ok = SUCCEEDED(GetHGlobalFromStream(stream.p, &mem)) && mem;
            STATSTG st{};
            ok = ok && SUCCEEDED(stream->Stat(&st, STATFLAG_NONAME));
            if (ok) {
                const size_t n = size_t(st.cbSize.QuadPart);
                const void* src = GlobalLock(mem);
                ok = src != nullptr;
                if (ok) { png.assign(static_cast<const uint8_t*>(src), static_cast<const uint8_t*>(src) + n); GlobalUnlock(mem); }
            }
        }
    }
    if (SUCCEEDED(init)) CoUninitialize();
    if (!ok) err = "Windows Imaging Component could not write the PNG";
    return ok;
}

} // namespace

// Any picture Windows can read (WebP, GIF, TIFF, HEIF with its extension, ...) as 8-bit RGBA, then PNG. Used when a
// picture attached in foobar2000 is none of JPEG, PNG, BMP or JPEG XL.
bool image_to_png(const uint8_t* p, size_t n, std::vector<uint8_t>& png, std::string& err) {
    const HRESULT init = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    bool ok = false;
    uint32_t w = 0, h = 0;
    std::vector<uint8_t> bgra;
    {
        Com<IWICImagingFactory> factory;
        Com<IWICStream> stream;
        Com<IWICBitmapDecoder> decoder;
        Com<IWICBitmapFrameDecode> frame;
        Com<IWICFormatConverter> conv;
        ok = n <= 0xffffffffu
            && SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory.p)))
            && SUCCEEDED(factory->CreateStream(&stream))
            && SUCCEEDED(stream->InitializeFromMemory(const_cast<BYTE*>(p), DWORD(n)))
            && SUCCEEDED(factory->CreateDecoderFromStream(stream.p, nullptr, WICDecodeMetadataCacheOnDemand, &decoder))
            && SUCCEEDED(decoder->GetFrame(0, &frame))
            && SUCCEEDED(factory->CreateFormatConverter(&conv))
            && SUCCEEDED(conv->Initialize(frame.p, GUID_WICPixelFormat32bppBGRA, WICBitmapDitherTypeNone, nullptr, 0.0,
                                          WICBitmapPaletteTypeCustom))
            && SUCCEEDED(conv->GetSize(&w, &h)) && w && h && w <= kMaxSide && h <= kMaxSide;
        if (ok) {
            bgra.resize(size_t(w) * h * 4);
            ok = SUCCEEDED(conv->CopyPixels(nullptr, w * 4, UINT(bgra.size()), bgra.data()));
        }
    }
    if (SUCCEEDED(init)) CoUninitialize();
    if (!ok) { err = "this picture format cannot be read"; return false; }
    for (size_t i = 0; i < bgra.size(); i += 4) std::swap(bgra[i], bgra[i + 2]);   // to RGBA
    return encode_png(w, h, bgra, png, err);
}

bool jxl_to_png(const uint8_t* jxl, size_t bytes, std::vector<uint8_t>& png, std::string& err) {
    uint32_t w = 0, h = 0;
    std::vector<uint8_t> rgba;
    if (!decode_jxl(jxl, bytes, w, h, rgba, err)) return false;
    return encode_png(w, h, rgba, png, err);
}

} // namespace fiv
