#pragma once
#include <windows.h>
#include <memory>
#include <stdexcept>
#include "bmp_utils.h"

struct DeleteObjectDeleter {
    void operator()(HGDIOBJ obj) const { if (obj) DeleteObject(obj); }
};

struct DeleteDCDeleter {
    void operator()(HDC hdc) const { if (hdc) DeleteDC(hdc); }
};

struct ReleaseDCDeleter {
    HWND hwnd;
    ReleaseDCDeleter(HWND hwnd = nullptr) : hwnd(hwnd) {}
    void operator()(HDC hdc) const { if (hdc) ReleaseDC(hwnd, hdc); }
};

using UniqueHBITMAP = std::unique_ptr<std::remove_pointer_t<HBITMAP>, DeleteObjectDeleter>;
using UniqueMemDC = std::unique_ptr<std::remove_pointer_t<HDC>, DeleteDCDeleter>;
using UniqueWindowDC = std::unique_ptr<std::remove_pointer_t<HDC>, ReleaseDCDeleter>;

class ScreenCapturer {
public:
    ImageInfo CaptureScreen() {
        return CaptureRegion(0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN));
    }

    ImageInfo CaptureRegion(int x, int y, int width, int height) {
        UniqueWindowDC screenDC(GetDC(nullptr), ReleaseDCDeleter(nullptr));
        if (!screenDC) throw std::runtime_error("Failed to get target screen DC");

        UniqueMemDC memDC(CreateCompatibleDC(screenDC.get()));
        if (!memDC) throw std::runtime_error("Failed to create compatible DC");

        UniqueHBITMAP hBitmap(CreateCompatibleBitmap(screenDC.get(), width, height));
        if (!hBitmap) throw std::runtime_error("Failed to create compatible bitmap");

        HGDIOBJ oldBitmap = SelectObject(memDC.get(), hBitmap.get());

        if (!BitBlt(memDC.get(), 0, 0, width, height, screenDC.get(), x, y, SRCCOPY)) {
            throw std::runtime_error("BitBlt failed");
        }

        SelectObject(memDC.get(), oldBitmap);

        BITMAPINFOHEADER bi = { 0 };
        bi.biSize = sizeof(BITMAPINFOHEADER);
        bi.biWidth = width;
        bi.biHeight = -height;
        bi.biPlanes = 1;
        bi.biBitCount = 32;
        bi.biCompression = BI_RGB;

        ImageInfo result;
        result.width = width;
        result.height = height;
        result.pixels.resize(4 * width * height); 

        GetDIBits(screenDC.get(), hBitmap.get(), 0, height, result.pixels.data(), (BITMAPINFO*)&bi, DIB_RGB_COLORS);

        return result;
    }
};
