#pragma once
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <gdiplus.h>
#include <string>
#include <vector>
#include <cmath>
#include <cstring>
#include <algorithm>

namespace PdfImport {
using namespace Gdiplus;

struct Api {
    HMODULE module = nullptr;
    bool ready = false;
    typedef void (__stdcall *InitFn)();
    typedef void (__stdcall *DestroyFn)();
    typedef void* (__stdcall *LoadDocumentFn)(const char*, const char*);
    typedef int (__stdcall *GetPageCountFn)(void*);
    typedef void* (__stdcall *LoadPageFn)(void*, int);
    typedef double (__stdcall *GetPageDimensionFn)(void*);
    typedef void* (__stdcall *BitmapCreateFn)(int, int, int);
    typedef void (__stdcall *BitmapFillRectFn)(void*, int, int, int, int, unsigned int);
    typedef void* (__stdcall *BitmapBufferFn)(void*);
    typedef int (__stdcall *BitmapStrideFn)(void*);
    typedef void (__stdcall *RenderPageFn)(void*, void*, int, int, int, int, int, int);
    typedef void (__stdcall *BitmapDestroyFn)(void*);
    typedef void (__stdcall *ClosePageFn)(void*);
    typedef void (__stdcall *CloseDocumentFn)(void*);

    InitFn init = nullptr;
    DestroyFn destroy = nullptr;
    LoadDocumentFn loadDocument = nullptr;
    GetPageCountFn getPageCount = nullptr;
    LoadPageFn loadPage = nullptr;
    GetPageDimensionFn getPageWidth = nullptr;
    GetPageDimensionFn getPageHeight = nullptr;
    BitmapCreateFn bitmapCreate = nullptr;
    BitmapFillRectFn bitmapFillRect = nullptr;
    BitmapBufferFn bitmapBuffer = nullptr;
    BitmapStrideFn bitmapStride = nullptr;
    RenderPageFn renderPage = nullptr;
    BitmapDestroyFn bitmapDestroy = nullptr;
    ClosePageFn closePage = nullptr;
    CloseDocumentFn closeDocument = nullptr;

    template<typename T> bool Bind(T& target, const char* name) {
        target = reinterpret_cast<T>(GetProcAddress(module, name));
        return target != nullptr;
    }

    Api() {
        wchar_t exe[MAX_PATH] = {};
        if (!GetModuleFileNameW(nullptr, exe, MAX_PATH)) return;
        std::wstring folder(exe);
        size_t slash = folder.find_last_of(L"\\/");
        if (slash == std::wstring::npos) return;
        folder.resize(slash);
        module = LoadLibraryW((folder + L"\\pdfium.dll").c_str());
        if (!module) return;

        bool ok =
            Bind(init, "FPDF_InitLibrary") &&
            Bind(destroy, "FPDF_DestroyLibrary") &&
            Bind(loadDocument, "FPDF_LoadDocument") &&
            Bind(getPageCount, "FPDF_GetPageCount") &&
            Bind(loadPage, "FPDF_LoadPage") &&
            Bind(getPageWidth, "FPDF_GetPageWidth") &&
            Bind(getPageHeight, "FPDF_GetPageHeight") &&
            Bind(bitmapCreate, "FPDFBitmap_Create") &&
            Bind(bitmapFillRect, "FPDFBitmap_FillRect") &&
            Bind(bitmapBuffer, "FPDFBitmap_GetBuffer") &&
            Bind(bitmapStride, "FPDFBitmap_GetStride") &&
            Bind(renderPage, "FPDF_RenderPageBitmap") &&
            Bind(bitmapDestroy, "FPDFBitmap_Destroy") &&
            Bind(closePage, "FPDF_ClosePage") &&
            Bind(closeDocument, "FPDF_CloseDocument");
        if (!ok) {
            FreeLibrary(module);
            module = nullptr;
            return;
        }
        init();
        ready = true;
    }

    ~Api() {
        if (ready && destroy) destroy();
        if (module) FreeLibrary(module);
    }
};

inline Api& GetApi() {
    static Api api;
    return api;
}

inline bool Utf8Path(const std::wstring& path, std::string& utf8) {
    int needed = WideCharToMultiByte(CP_UTF8, 0, path.c_str(), -1, nullptr, 0, nullptr, nullptr);
    if (needed <= 1) return false;
    std::vector<char> buffer(static_cast<size_t>(needed));
    if (!WideCharToMultiByte(CP_UTF8, 0, path.c_str(), -1, buffer.data(), needed, nullptr, nullptr)) return false;
    utf8.assign(buffer.data());
    return true;
}

inline bool GetJpegEncoder(CLSID& clsid) {
    UINT count = 0, bytes = 0;
    if (GetImageEncodersSize(&count, &bytes) != Ok || !bytes) return false;
    std::vector<BYTE> storage(bytes);
    ImageCodecInfo* codecs = reinterpret_cast<ImageCodecInfo*>(storage.data());
    if (GetImageEncoders(count, bytes, codecs) != Ok) return false;
    for (UINT i = 0; i < count; ++i) {
        if (wcscmp(codecs[i].MimeType, L"image/jpeg") == 0) {
            clsid = codecs[i].Clsid;
            return true;
        }
    }
    return false;
}

inline bool SaveRenderedJpeg(Bitmap& bitmap, const std::wstring& path) {
    static CLSID jpeg = {};
    static bool encoderFound = GetJpegEncoder(jpeg);
    if (!encoderFound) return false;
    ULONG quality = 92;
    EncoderParameters parameters = {};
    parameters.Count = 1;
    parameters.Parameter[0].Guid = EncoderQuality;
    parameters.Parameter[0].Type = EncoderParameterValueTypeLong;
    parameters.Parameter[0].NumberOfValues = 1;
    parameters.Parameter[0].Value = &quality;
    return bitmap.Save(path.c_str(), &jpeg, &parameters) == Ok;
}

inline bool RenderPdfToImages(const std::wstring& pdfPath,
                              const std::wstring& outputDirectory,
                              std::vector<std::wstring>& outputPaths,
                              std::wstring& error) {
    Api& api = GetApi();
    if (!api.ready) {
        error = L"PDF rendering engine (pdfium.dll) is missing or could not be loaded.";
        return false;
    }

    std::string utf8;
    if (!Utf8Path(pdfPath, utf8)) {
        error = L"Could not convert the PDF file path.";
        return false;
    }

    void* document = api.loadDocument(utf8.c_str(), nullptr);
    if (!document) {
        error = L"Could not open the PDF. It may be damaged, encrypted, or password-protected.";
        return false;
    }

    int pageCount = api.getPageCount(document);
    if (pageCount <= 0 || pageCount > 2000) {
        api.closeDocument(document);
        error = L"The PDF has no pages or exceeds the 2,000-page import limit.";
        return false;
    }

    std::vector<std::wstring> rendered;
    CLSID jpegCheck = {};
    if (!GetJpegEncoder(jpegCheck)) {
        api.closeDocument(document);
        error = L"The JPEG image encoder is unavailable.";
        return false;
    }

    for (int index = 0; index < pageCount; ++index) {
        void* page = api.loadPage(document, index);
        if (!page) {
            error = L"Could not read a page from the PDF.";
            break;
        }

        double widthPoints = api.getPageWidth(page);
        double heightPoints = api.getPageHeight(page);
        if (!(widthPoints > 0.0 && heightPoints > 0.0) ||
            widthPoints > 20000.0 || heightPoints > 20000.0) {
            api.closePage(page);
            error = L"The PDF contains a page with invalid or unsupported dimensions.";
            break;
        }

        const double dpiScale = 200.0 / 72.0;
        double scale = dpiScale;
        double pixelWidth = widthPoints * scale;
        double pixelHeight = heightPoints * scale;
        const double maxDimension = 6000.0;
        const double maxPixels = 20000000.0;
        if (pixelWidth > maxDimension || pixelHeight > maxDimension ||
            pixelWidth * pixelHeight > maxPixels) {
            double dimensionScale = (std::min)(maxDimension / pixelWidth, maxDimension / pixelHeight);
            double pixelScale = std::sqrt(maxPixels / (pixelWidth * pixelHeight));
            scale *= (std::min)(dimensionScale, pixelScale);
            pixelWidth = widthPoints * scale;
            pixelHeight = heightPoints * scale;
        }

        int width = (std::max)(1, static_cast<int>(std::ceil(pixelWidth)));
        int height = (std::max)(1, static_cast<int>(std::ceil(pixelHeight)));
        void* pdfBitmap = api.bitmapCreate(width, height, 1);
        if (!pdfBitmap) {
            api.closePage(page);
            error = L"Not enough memory to render a PDF page.";
            break;
        }

        api.bitmapFillRect(pdfBitmap, 0, 0, width, height, 0xFFFFFFFF);
        api.renderPage(pdfBitmap, page, 0, 0, width, height, 0, 0x01);
        void* sourcePixels = api.bitmapBuffer(pdfBitmap);
        int sourceStride = api.bitmapStride(pdfBitmap);
        bool saved = false;

        if (sourcePixels && sourceStride >= width * 4) {
            Bitmap image(width, height, PixelFormat32bppARGB);
            Rect rect(0, 0, width, height);
            BitmapData data = {};
            if (image.GetLastStatus() == Ok &&
                image.LockBits(&rect, ImageLockModeWrite, PixelFormat32bppARGB, &data) == Ok) {
                for (int y = 0; y < height; ++y) {
                    BYTE* destination = reinterpret_cast<BYTE*>(data.Scan0) + y * data.Stride;
                    const BYTE* source = reinterpret_cast<const BYTE*>(sourcePixels) + y * sourceStride;
                    memcpy(destination, source, static_cast<size_t>(width) * 4);
                }
                image.UnlockBits(&data);

                wchar_t tempName[MAX_PATH] = {};
                if (GetTempFileNameW(outputDirectory.c_str(), L"PDF", 0, tempName)) {
                    DeleteFileW(tempName);
                    std::wstring output = tempName;
                    output += L".jpg";
                    saved = SaveRenderedJpeg(image, output);
                    if (saved) rendered.push_back(output);
                    else DeleteFileW(output.c_str());
                }
            }
        }

        api.bitmapDestroy(pdfBitmap);
        api.closePage(page);
        if (!saved) {
            if (error.empty()) error = L"Could not save a rendered PDF page.";
            break;
        }
    }

    api.closeDocument(document);
    if (!error.empty() || static_cast<int>(rendered.size()) != pageCount) {
        for (const auto& path : rendered) DeleteFileW(path.c_str());
        return false;
    }

    outputPaths.insert(outputPaths.end(), rendered.begin(), rendered.end());
    return true;
}
}
