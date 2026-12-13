#include <windows.h>
#include <gdiplus.h>
#include "UI.h"

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR, int nCmdShow) {
    // Enable DPI Awareness for crisp typography on modern displays
    SetProcessDPIAware();

    // Initialize Windows GDI+ Graphics Subsystem
    Gdiplus::GdiplusStartupInput gdiplusStartupInput;
    ULONG_PTR gdiplusToken;
    if (Gdiplus::GdiplusStartup(&gdiplusToken, &gdiplusStartupInput, NULL) != Gdiplus::Ok) {
        MessageBoxW(NULL, L"Failed to initialize GDI+ graphics subsystem.", L"Startup Error", MB_ICONERROR);
        return 1;
    }

    int exitCode = 0;
    {
        NovaBankingUI app(hInstance);
        if (app.initialize(nCmdShow)) {
            exitCode = app.runMessageLoop();
        }
    }

    Gdiplus::GdiplusShutdown(gdiplusToken);
    return exitCode;
}
