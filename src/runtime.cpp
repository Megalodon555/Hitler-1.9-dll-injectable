#include "diagnostics.hpp"
#include "jvm_session.hpp"
#include "overlay.hpp"
#include "runtime_bootstrap.hpp"

#include <windows.h>
#include <strsafe.h>

void minecraft_native::Report(std::string_view message) noexcept {
    OutputDebugStringA(message.data());

    wchar_t path[MAX_PATH];
    const DWORD length = GetTempPathW(ARRAYSIZE(path), path);
    if (!length || length >= ARRAYSIZE(path) ||
        FAILED(StringCchPrintfW(path + length, ARRAYSIZE(path) - length,
                                L"MinecraftNative-%lu.log", GetCurrentProcessId()))) {
        return;
    }

    const HANDLE file = CreateFileW(path, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                   nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file != INVALID_HANDLE_VALUE) {
        DWORD written = 0;
        WriteFile(file, message.data(), static_cast<DWORD>(message.size()), &written, nullptr);
        CloseHandle(file);
    }
}

namespace {

using minecraft_native::JvmSession;
using minecraft_native::Report;
using minecraft_native::RuntimeStatus;

SRWLOCK lifecycleLock = SRWLOCK_INIT;
HANDLE workerThread = nullptr;
HANDLE stopEvent = nullptr;
HANDLE readyEvent = nullptr;

class LifecycleGuard {
public:
    LifecycleGuard() noexcept { AcquireSRWLockExclusive(&lifecycleLock); }
    ~LifecycleGuard() { ReleaseSRWLockExclusive(&lifecycleLock); }
    LifecycleGuard(const LifecycleGuard&) = delete;
    LifecycleGuard& operator=(const LifecycleGuard&) = delete;
};

std::string_view StatusMessage(RuntimeStatus status) noexcept {
    switch (status) {
    case RuntimeStatus::Ok: return "JNI 1.8 and JVMTI 1.2 ready\r\n";
    case RuntimeStatus::JvmModuleNotLoaded: return "Start failed: jvm.dll is not loaded in this process\r\n";
    case RuntimeStatus::JvmEntryPointMissing: return "Start failed: JNI_GetCreatedJavaVMs is missing\r\n";
    case RuntimeStatus::JvmQueryFailed: return "Start failed: JNI_GetCreatedJavaVMs returned an error\r\n";
    case RuntimeStatus::NoCreatedVm: return "Start failed: no Java VM has been created\r\n";
    case RuntimeStatus::JniEnvironmentUnavailable: return "Start failed: JNI 1.8 is unavailable\r\n";
    case RuntimeStatus::ThreadAttachFailed: return "Start failed: could not attach the worker to the JVM\r\n";
    case RuntimeStatus::JvmtiUnavailable: return "Start failed: JVMTI 1.2 is unavailable\r\n";
    case RuntimeStatus::WindowsError: return "Worker failed: Windows synchronization error\r\n";
    case RuntimeStatus::JvmtiDisposeFailed: return "Stop failed: could not dispose the JVMTI environment\r\n";
    case RuntimeStatus::ThreadDetachFailed: return "Stop failed: could not detach the worker from the JVM\r\n";
    case RuntimeStatus::OverlayUnavailable: return "Start failed: could not install the overlay\r\n";
    case RuntimeStatus::OverlayShutdownFailed: return "Stop failed: overlay is not safe to unload\r\n";
    }
    return "Worker failed: unknown status\r\n";
}

DWORD WINAPI RunWorker(void*) noexcept {
    JvmSession session;
    RuntimeStatus status = session.Open();
    if (status == RuntimeStatus::Ok) {
        Report(StatusMessage(status));
        if (!minecraft_native::InstallOverlay(session.vm(), session.jni(), session.jvmti())) {
            status = RuntimeStatus::OverlayUnavailable;
        } else {
            if (!SetEvent(readyEvent) || WaitForSingleObject(stopEvent, INFINITE) != WAIT_OBJECT_0) {
                status = RuntimeStatus::WindowsError;
            }
            if (!minecraft_native::RemoveOverlay(session.jni())) {
                status = RuntimeStatus::OverlayShutdownFailed;
            }
        }
    }

    const RuntimeStatus cleanupStatus = session.Close();
    if (cleanupStatus != RuntimeStatus::Ok) {
        status = cleanupStatus;
    }
    Report(status == RuntimeStatus::Ok ? "Worker stopped; JNI and JVMTI released\r\n" : StatusMessage(status));
    return static_cast<DWORD>(status);
}

void CloseHandles() noexcept {
    HANDLE* const handles[] = {&workerThread, &stopEvent, &readyEvent};
    for (HANDLE* handle : handles) {
        if (*handle) {
            CloseHandle(*handle);
            *handle = nullptr;
        }
    }
}

// The caller has observed thread exit and holds lifecycleLock.
RuntimeStatus CollectWorker() noexcept {
    DWORD exitCode = 0;
    if (!GetExitCodeThread(workerThread, &exitCode)) {
        return RuntimeStatus::WindowsError;
    }

    const auto status = static_cast<RuntimeStatus>(exitCode);
    if (status != RuntimeStatus::JvmtiDisposeFailed && status != RuntimeStatus::ThreadDetachFailed &&
        status != RuntimeStatus::OverlayShutdownFailed) {
        CloseHandles();
    }
    return status;
}

} // namespace

bool minecraft_native::ScheduleWorker() noexcept {
    // Called during process attach or with lifecycleLock held. Do not wait here.
    stopEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    readyEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!stopEvent || !readyEvent) {
        CloseHandles();
        return false;
    }

    workerThread = CreateThread(nullptr, 0, RunWorker, nullptr, 0, nullptr);
    if (!workerThread) {
        CloseHandles();
        return false;
    }
    return true;
}

void minecraft_native::RequestStop() noexcept {
    SetEvent(stopEvent);
}

extern "C" RuntimeStatus __cdecl Start() noexcept {
    const LifecycleGuard guard;
    if (!workerThread && !minecraft_native::ScheduleWorker()) {
        return RuntimeStatus::WindowsError;
    }

    const HANDLE handles[] = {workerThread, readyEvent};
    switch (WaitForMultipleObjects(2, handles, FALSE, INFINITE)) {
    case WAIT_OBJECT_0:
        return CollectWorker();
    case WAIT_OBJECT_0 + 1:
        return RuntimeStatus::Ok;
    default:
        return RuntimeStatus::WindowsError;
    }
}

extern "C" RuntimeStatus __cdecl Stop() noexcept {
    const LifecycleGuard guard;
    if (!workerThread) {
        return RuntimeStatus::Ok;
    }
    if (!SetEvent(stopEvent) || WaitForSingleObject(workerThread, INFINITE) != WAIT_OBJECT_0) {
        return RuntimeStatus::WindowsError;
    }
    const RuntimeStatus status = CollectWorker();
    // Initialization may have failed, but the DLL can still be unloaded after cleanup.
    return workerThread ? status : RuntimeStatus::Ok;
}
