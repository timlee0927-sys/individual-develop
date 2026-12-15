#pragma once
#include <Windows.h>
#include <commdlg.h>
#pragma comment(lib, "Comdlg32.lib")

// choose file from window
static bool OpenFileFromWindow(char* outPath, size_t outPathSize)
{
    char selectedPath[MAX_PATH] = {};

    OPENFILENAMEA ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.lpstrFile = selectedPath;
    ofn.nMaxFile = MAX_PATH;

    ofn.lpstrFilter =
        "Image Files\0*.png;*.jpg;*.jpeg;*.bmp;*.dds\0"
        "PNG Files\0*.png\0"
        "All Files\0*.*\0";

    ofn.nFilterIndex = 1;
    ofn.Flags = OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR; // ゲームの現在の作業ディレクトリを変更しない

    if (!GetOpenFileNameA(&ofn))
        return false;

    strcpy_s(outPath, outPathSize, selectedPath);
    return true;
}