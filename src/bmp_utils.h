#pragma once
#include <windows.h>
#include <vector>
#include <string>
#include <cstdint>
#include <stdexcept>

struct ImageInfo {
    int width;
    int height;
    std::vector<uint8_t> pixels; // BGRA format
};

inline void SaveAsBMP(const ImageInfo& img, const std::string& filename) {
    BITMAPFILEHEADER bfh = { 0 };
    BITMAPINFOHEADER bih = { 0 };

    bfh.bfType = 0x4D42; // "BM"
    bfh.bfOffBits = sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER);
    bfh.bfSize = bfh.bfOffBits + (DWORD)img.pixels.size();

    bih.biSize = sizeof(BITMAPINFOHEADER);
    bih.biWidth = img.width;
    bih.biHeight = -img.height; // top-down
    bih.biPlanes = 1;
    bih.biBitCount = 32;
    bih.biCompression = BI_RGB;

    FILE* file = nullptr;
    fopen_s(&file, filename.c_str(), "wb");
    if (!file) throw std::runtime_error("Failed to open file for writing: " + filename);

    fwrite(&bfh, sizeof(BITMAPFILEHEADER), 1, file);
    fwrite(&bih, sizeof(BITMAPINFOHEADER), 1, file);
    fwrite(img.pixels.data(), 1, img.pixels.size(), file);
    fclose(file);
}

inline ImageInfo LoadBMP(const std::string& filename) {
    // Load as 32-bit parrent-independent bitmap
    HBITMAP hBitmap = (HBITMAP)LoadImageA(NULL, filename.c_str(), IMAGE_BITMAP, 0, 0, LR_LOADFROMFILE | LR_CREATEDIBSECTION);
    if (!hBitmap) throw std::runtime_error("Failed to load BMP: " + filename);

    BITMAP bm;
    GetObject(hBitmap, sizeof(bm), &bm);

    ImageInfo img;
    img.width = bm.bmWidth;
    img.height = bm.bmHeight;
    img.pixels.resize(bm.bmWidth * bm.bmHeight * 4);

    BITMAPINFOHEADER bih = { 0 };
    bih.biSize = sizeof(BITMAPINFOHEADER);
    bih.biWidth = bm.bmWidth;
    bih.biHeight = -bm.bmHeight; // top-down
    bih.biPlanes = 1;
    bih.biBitCount = 32;
    bih.biCompression = BI_RGB;

    HDC hdc = GetDC(NULL);
    GetDIBits(hdc, hBitmap, 0, bm.bmHeight, img.pixels.data(), (BITMAPINFO*)&bih, DIB_RGB_COLORS);
    ReleaseDC(NULL, hdc);
    
    DeleteObject(hBitmap);
    return img;
}
