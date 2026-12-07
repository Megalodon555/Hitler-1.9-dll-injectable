#pragma once

#include <windows.h>

namespace minecraft_native {

struct RadarSnapshot {
    int near10 = 0;
    int near30 = 0;
    int near50 = 0;
    int angle = 0;
    wchar_t closest[64] = L"none";
};

class RadarWindow {
public:
    void Open() noexcept;
    void Close() noexcept;
    void Update(const RadarSnapshot& snapshot) noexcept;
    void Pump() noexcept;
    bool open() const noexcept { return hwnd_ != nullptr; }

private:
    static LRESULT CALLBACK WindowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam,
                                       UINT_PTR id, DWORD_PTR data) noexcept;
    HWND hwnd_ = nullptr;
    HWND label_ = nullptr;
};

} // namespace minecraft_native
