#include "swap_hook.hpp"

#include <cstring>

namespace minecraft_native {
namespace {

void* volatile* FindSwapImport(HMODULE module) noexcept {
    auto* const base = reinterpret_cast<unsigned char*>(module);
    const auto* const dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE) return nullptr;
    const auto* const nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(base + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE) return nullptr;

    const auto directory = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (!directory.VirtualAddress) return nullptr;
    const auto* library = reinterpret_cast<const IMAGE_IMPORT_DESCRIPTOR*>(base + directory.VirtualAddress);
    const auto* const end = library + directory.Size / sizeof(*library);
    for (; library < end && library->Name; ++library) {
        if (!library->OriginalFirstThunk || !library->FirstThunk) continue;
        const auto* const dll = reinterpret_cast<const char*>(base + library->Name);
        const bool gdi = lstrcmpiA(dll, "gdi32.dll") == 0;
        const bool wgl = lstrcmpiA(dll, "opengl32.dll") == 0;
        if (!gdi && !wgl) continue;

        const auto* name = reinterpret_cast<const IMAGE_THUNK_DATA*>(base + library->OriginalFirstThunk);
        auto* address = reinterpret_cast<IMAGE_THUNK_DATA*>(base + library->FirstThunk);
        for (; name->u1.AddressOfData; ++name, ++address) {
            if (IMAGE_SNAP_BY_ORDINAL(name->u1.Ordinal)) continue;
            const auto* const entry = reinterpret_cast<const IMAGE_IMPORT_BY_NAME*>(base + name->u1.AddressOfData);
            if (std::strcmp(reinterpret_cast<const char*>(entry->Name), gdi ? "SwapBuffers" : "wglSwapBuffers") == 0) {
                return reinterpret_cast<void* volatile*>(&address->u1.Function);
            }
        }
    }
    return nullptr;
}

bool ReplaceImport(void* volatile* slot, void* expected, void* newValue) noexcept {
    DWORD protection = 0;
    auto* const address = const_cast<void**>(slot);
    if (!VirtualProtect(address, sizeof(*address), PAGE_READWRITE, &protection)) return false;
    const bool replaced = InterlockedCompareExchangePointer(slot, newValue, expected) == expected;
    DWORD ignored = 0;
    VirtualProtect(address, sizeof(*address), protection, &ignored);
    return replaced;
}

} // namespace

bool SwapHook::Install(HMODULE lwjgl, Swap detour) noexcept {
    auto* const slot = FindSwapImport(lwjgl);
    if (!slot) return false;
    void* const target = *slot;
    if (!target) return false;

    original_ = reinterpret_cast<Swap>(target);
    if (!ReplaceImport(slot, target, reinterpret_cast<void*>(detour))) {
        original_ = nullptr;
        return false;
    }
    slot_ = slot;
    return true;
}

bool SwapHook::Remove(Swap detour) noexcept {
    if (!slot_) return true;
    if (!ReplaceImport(slot_, reinterpret_cast<void*>(detour), reinterpret_cast<void*>(original_))) {
        return false;
    }
    slot_ = nullptr;
    return true;
}

} // namespace minecraft_native
