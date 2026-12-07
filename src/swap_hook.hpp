#pragma once

#include <windows.h>

namespace minecraft_native {

// All changes to the LWJGL import are made while holding its Java display monitor.
class SwapHook {
public:
    using Swap = BOOL (WINAPI*)(HDC);

    bool Install(HMODULE lwjgl, Swap detour) noexcept;
    bool Remove(Swap detour) noexcept;
    Swap original() const noexcept { return original_; }

private:
    void* volatile* slot_ = nullptr;
    Swap original_ = nullptr;
};

} // namespace minecraft_native
