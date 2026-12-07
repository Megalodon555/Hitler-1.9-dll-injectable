#pragma once

#include <cstdint>

namespace minecraft_native {

enum class RuntimeStatus : std::uint32_t {
    Ok = 0,
    JvmModuleNotLoaded = 1,
    JvmEntryPointMissing = 2,
    JvmQueryFailed = 3,
    NoCreatedVm = 4,
    JniEnvironmentUnavailable = 5,
    ThreadAttachFailed = 6,
    JvmtiUnavailable = 7,
    WindowsError = 8,
    JvmtiDisposeFailed = 9,
    ThreadDetachFailed = 10,
    OverlayUnavailable = 11,
    OverlayShutdownFailed = 12,
};

using RuntimeOperation = RuntimeStatus (__cdecl*)() noexcept;

} // namespace minecraft_native

extern "C" minecraft_native::RuntimeStatus __cdecl Start() noexcept;
extern "C" minecraft_native::RuntimeStatus __cdecl Stop() noexcept;
