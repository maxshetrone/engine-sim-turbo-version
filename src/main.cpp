#include "../include/engine_sim_application.h"

#include <iostream>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

namespace {

// v2.2.0: per-monitor DPI awareness. Delta only calls SetProcessDPIAware()
// (system aware), so on a monitor running at 125-150 % Windows scaling the
// window is bitmap-stretched by Windows and the whole UI looks stretched /
// blurry. PMv2 renders at the real pixel size on every monitor. Older
// Windows (no SetProcessDpiAwarenessContext) falls back to system aware.
void EnablePerMonitorDpiAwareness() {
    HMODULE user32 = GetModuleHandleW(L"user32.dll");
    if (user32 != nullptr) {
        typedef BOOL(WINAPI *SetDpiContextFn)(HANDLE);
        SetDpiContextFn setContext = (SetDpiContextFn)GetProcAddress(
            user32, "SetProcessDpiAwarenessContext");
        if (setContext != nullptr) {
            // DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2 == (HANDLE)-4
            if (setContext((HANDLE)-4)) return;
        }
    }
    SetProcessDPIAware();
}

} // anonymous namespace

int WINAPI WinMain(
    _In_ HINSTANCE hInstance,
    _In_opt_ HINSTANCE hPrevInstance,
    _In_ LPSTR lpCmdLine,
    _In_ int nCmdShow)
{
    (void)nCmdShow;
    (void)lpCmdLine;
    (void)hPrevInstance;

    EnablePerMonitorDpiAwareness();

    EngineSimApplication application;
    application.initialize((void *)&hInstance, ysContextObject::DeviceAPI::DirectX11);
    application.run();
    application.destroy();

    return 0;
}
