#include "radar_window.hpp"
#include "owner_callback.hpp"

#include <commctrl.h>
#include <strsafe.h>

namespace minecraft_native {

void RadarWindow::Open() noexcept {
    if (hwnd_) {
        SetForegroundWindow(hwnd_);
        return;
    }

    hwnd_ = CreateWindowExW(WS_EX_TOOLWINDOW, L"STATIC", L"External radar",
                            WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU,
                            CW_USEDEFAULT, CW_USEDEFAULT, 290, 175,
                            nullptr, nullptr, nullptr, nullptr);
    if (!hwnd_) return;
    if (!SetWindowSubclass(hwnd_, WindowProc, 1, reinterpret_cast<DWORD_PTR>(this))) {
        DestroyWindow(hwnd_);
        hwnd_ = nullptr;
        return;
    }
    label_ = CreateWindowExW(0, L"STATIC", L"", WS_CHILD | WS_VISIBLE | SS_NOPREFIX,
                             12, 12, 250, 112, hwnd_, nullptr, nullptr, nullptr);
    if (!label_) {
        Close();
        return;
    }
    SendMessageW(label_, WM_SETFONT, reinterpret_cast<WPARAM>(GetStockObject(DEFAULT_GUI_FONT)), TRUE);
    Update({});
    ShowWindow(hwnd_, SW_SHOWNOACTIVATE);
}

void RadarWindow::Close() noexcept {
    if (hwnd_) DestroyWindow(hwnd_);
}

void RadarWindow::Update(const RadarSnapshot& snapshot) noexcept {
    if (!label_) return;
    wchar_t text[196];
    if (SUCCEEDED(StringCchPrintfW(text, ARRAYSIZE(text),
                  L"Within 10 blocks: %d\r\nWithin 30 blocks: %d\r\nWithin 50 blocks: %d"
                  L"\r\n\r\nClosest player: %ls\r\nHorizontal angle: %d",
                  snapshot.near10, snapshot.near30, snapshot.near50, snapshot.closest, snapshot.angle))) {
        SetWindowTextW(label_, text);
    }
}

void RadarWindow::Pump() noexcept {
    MSG message{};
    while (hwnd_ && PeekMessageW(&message, hwnd_, 0, 0, PM_REMOVE)) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
}

LRESULT CALLBACK RadarWindow::WindowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam,
                                         UINT_PTR id, DWORD_PTR data) noexcept {
    const OwnerCallback callback;
    auto& window = *reinterpret_cast<RadarWindow*>(data);
    if (message == WM_CLOSE) {
        window.Close();
        return 0;
    }
    if (message == WM_NCDESTROY) {
        RemoveWindowSubclass(hwnd, WindowProc, id);
        window.hwnd_ = nullptr;
        window.label_ = nullptr;
    }
    return DefSubclassProc(hwnd, message, wParam, lParam);
}

} // namespace minecraft_native
