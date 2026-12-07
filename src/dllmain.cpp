#include "runtime_bootstrap.hpp"

#include <windows.h>

BOOL WINAPI DllMain(HINSTANCE, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        // Schedule only. Windows runs the worker after DLL initialization.
        return minecraft_native::ScheduleWorker() ? TRUE : FALSE;
    }
    return TRUE;
}
