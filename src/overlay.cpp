#include "overlay.hpp"
#include "diagnostics.hpp"
#include "game_sdk.hpp"
#include "owner_callback.hpp"
#include "pause_menu.hpp"
#include "radar_window.hpp"
#include "runtime_bootstrap.hpp"
#include "swap_hook.hpp"
#include "tick_hook.hpp"
#include "tick_modules.hpp"

#include <commctrl.h>
#include <shellapi.h>
#include <windowsx.h>
#include <gl/GL.h>

#include <atomic>
#include <imgui.h>
#include <backends/imgui_impl_opengl2.h>
#include <backends/imgui_impl_win32.h>

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT, WPARAM, LPARAM);

namespace minecraft_native {
namespace {

MinecraftSdk sdk;
PauseMenu pauseMenu;
SwapHook hook;
TickHook tickHook;
TickModules modules;
RadarWindow radar;
JavaVM* javaVm = nullptr;
jvmtiEnv* instrumentation = nullptr;
jobject lwjglMonitor = nullptr; // Local reference owned by the worker.
UINT shutdownMessage = 0;
std::atomic<HWND> gameWindow{nullptr};

// The game window's owner thread also owns the WGL and ImGui contexts.
HGLRC renderContext = nullptr;
HDC renderDc = nullptr;
HCURSOR cursorBeforeMenu = nullptr;
HWND failedWindow = nullptr;
bool menuOpen = false;
bool insertPressed = false;
bool pauseButtonPressed = false;
bool escapePressed = false;
bool menuFromPause = false;
bool restoreGrab = false;
bool overlayCaptured = false;
bool reportedPlayer = false;
bool reportedTick = false;

constexpr UINT_PTR subclassId = 1;
constexpr LPARAM wasAlreadyDown = 1L << 30;

LRESULT CALLBACK WindowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam,
                            UINT_PTR id, DWORD_PTR data) noexcept;

JNIEnv* CurrentEnv() noexcept {
    void* env = nullptr;
    return javaVm->GetEnv(&env, JNI_VERSION_1_8) == JNI_OK ? static_cast<JNIEnv*>(env) : nullptr;
}

void OnTick(JNIEnv* env) noexcept {
    const OwnerCallback callback;
    if (!reportedTick) {
        reportedTick = true;
        Report("Vanilla runTick reached the native tick handler\r\n");
    }
    radar.Pump();
    RadarSnapshot state;
    const bool freecamWasActive = modules.settings.freecam;
    modules.Run(env, radar.open() ? &state : nullptr);
    if (freecamWasActive != modules.settings.freecam) tickHook.SetFreecamPlayer(env, modules.FreecamPlayer());
    if (radar.open()) radar.Update(state);
}

void OnPacket(JNIEnv* env, jobject manager, jobject packet) noexcept {
    modules.Outgoing(env, manager, packet);
}

bool SetMenuOpen(bool open) noexcept {
    JNIEnv* const env = CurrentEnv();
    if (!env) return false;
    if (open) {
        bool grabbed = false;
        const HCURSOR previousCursor = GetCursor();
        if (!sdk.ReadMouseGrab(env, grabbed) || (grabbed && !sdk.SetMouseGrab(env, false))) {
            return false;
        }
        restoreGrab = grabbed;
        cursorBeforeMenu = previousCursor;
    } else {
        if (overlayCaptured && GetCapture() == gameWindow.load()) ReleaseCapture();
        overlayCaptured = false;
        if (GetForegroundWindow() == gameWindow.load()) {
            if (restoreGrab && sdk.WantsMouseGrab(env) && !sdk.SetMouseGrab(env, true)) return false;
            SetCursor(cursorBeforeMenu);
        }
        restoreGrab = false;
        cursorBeforeMenu = nullptr;
        menuFromPause = false;
    }

    menuOpen = open;
    ImGuiIO& io = ImGui::GetIO();
    io.ClearInputKeys();
    io.ClearInputMouse();
    io.MouseDrawCursor = open;
    if (open) {
        io.ConfigFlags &= ~ImGuiConfigFlags_NoMouseCursorChange;
    } else {
        io.ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;
    }
    Report(open ? "ImGui menu opened\r\n" : "ImGui menu closed\r\n");
    return true;
}

bool DestroyGui(HWND hwnd, bool windowDestroyed) noexcept {
    JNIEnv* const env = CurrentEnv();
    if ((!env || !pauseMenu.RemoveButton(env)) && !windowDestroyed) return false;
    if (env && (!tickHook.Remove(env) || !modules.Reset(env))) return false;
    radar.Close();
    if (radar.open()) return false;

    const HGLRC oldContext = wglGetCurrentContext();
    const HDC oldDc = wglGetCurrentDC();
    if (oldContext != renderContext && !wglMakeCurrent(renderDc, renderContext)) {
        // A destroyed window may have already lost its GL context.
        if (!windowDestroyed || (oldContext && !wglMakeCurrent(nullptr, nullptr))) return false;
    }

    if (!RemoveWindowSubclass(hwnd, WindowProc, subclassId) && !windowDestroyed) {
        if (wglGetCurrentContext() != oldContext) wglMakeCurrent(oldDc, oldContext);
        return false;
    }

    if (menuOpen && !windowDestroyed) SetMenuOpen(false);
    ImGui_ImplOpenGL2_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
    if (wglGetCurrentContext() != oldContext) wglMakeCurrent(oldDc, oldContext);

    renderContext = nullptr;
    renderDc = nullptr;
    menuOpen = false;
    insertPressed = false;
    pauseButtonPressed = false;
    escapePressed = false;
    menuFromPause = false;
    restoreGrab = false;
    overlayCaptured = false;
    cursorBeforeMenu = nullptr;
    gameWindow.store(nullptr);
    Report("ImGui shutdown; original window procedure restored\r\n");
    return true;
}

LRESULT CALLBACK WindowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam,
                            UINT_PTR, DWORD_PTR) noexcept {
    if (message == shutdownMessage) {
        if (OwnerCallback::Active()) return 2;
        const OwnerCallback callback;
        return DestroyGui(hwnd, false) ? 1 : 0;
    }
    const OwnerCallback callback;
    if (message == WM_NCDESTROY) {
        DestroyGui(hwnd, true);
        return DefSubclassProc(hwnd, message, wParam, lParam);
    }
    if (wParam == VK_INSERT && (message == WM_KEYDOWN || message == WM_KEYUP)) {
        if (message == WM_KEYDOWN && !(lParam & wasAlreadyDown)) insertPressed = true;
        return 0;
    }
    if (menuOpen && wParam == VK_ESCAPE && message == WM_KEYDOWN) {
        if (!(lParam & wasAlreadyDown)) escapePressed = true;
        return 0;
    }
    if (!menuOpen && pauseMenu.Visible() && message == WM_LBUTTONDOWN) {
        RECT area{};
        if (GetClientRect(hwnd, &area) &&
            pauseMenu.HitTest(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam), area.right, area.bottom)) {
            pauseButtonPressed = true;
        }
    }

    const bool release = message == WM_KEYUP || message == WM_LBUTTONUP || message == WM_RBUTTONUP ||
                         message == WM_MBUTTONUP || message == WM_XBUTTONUP;
    if (menuOpen || message == WM_SETFOCUS || message == WM_KILLFOCUS) {
        if (menuOpen && message >= WM_LBUTTONDOWN && message <= WM_XBUTTONDBLCLK &&
            message != WM_MOUSEWHEEL) {
            ImGui::GetIO().AddMousePosEvent(static_cast<float>(GET_X_LPARAM(lParam)),
                                           static_cast<float>(GET_Y_LPARAM(lParam)));
        }
        const HWND priorCapture = GetCapture();
        const LRESULT handled = ImGui_ImplWin32_WndProcHandler(hwnd, message, wParam, lParam);
        overlayCaptured = GetCapture() == hwnd && (overlayCaptured || !priorCapture);
        if (handled && menuOpen) return handled;
    }
    if (menuOpen && !release) {
        if (message == WM_INPUT) return DefWindowProcW(hwnd, message, wParam, lParam);
        if ((message >= WM_MOUSEFIRST && message <= WM_MOUSELAST) ||
            message == WM_KEYDOWN || message == WM_CHAR) {
            return 0;
        }
    }
    return DefSubclassProc(hwnd, message, wParam, lParam);
}

bool InitializeGui(HWND hwnd, HDC dc, HGLRC context) noexcept {
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::GetIO().IniFilename = nullptr;
    ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;
    ImGui::StyleColorsDark();
    if (!ImGui_ImplWin32_InitForOpenGL(hwnd)) {
        ImGui::DestroyContext();
        return false;
    }
    if (!ImGui_ImplOpenGL2_Init()) {
        ImGui_ImplWin32_Shutdown();
        ImGui::DestroyContext();
        return false;
    }
    if (!SetWindowSubclass(hwnd, WindowProc, subclassId, 0)) {
        ImGui_ImplOpenGL2_Shutdown();
        ImGui_ImplWin32_Shutdown();
        ImGui::DestroyContext();
        return false;
    }

    renderDc = dc;
    renderContext = context;
    gameWindow.store(hwnd);
    if (JNIEnv* const env = CurrentEnv()) {
        if (!tickHook.Install(env, instrumentation, OnTick, OnPacket)) {
            Report("Vanilla runTick hook unavailable\r\n");
            tickHook.Remove(env);
        } else {
            tickHook.SetKeepSprint(env, modules.settings.keepSprint);
            tickHook.SetReach(env, modules.settings.reach ? modules.settings.reachTenths / 10.0 : 3.0);
            tickHook.SetVelocity(env, modules.settings.velocity ? modules.settings.velocityPercent / 100.0 : 1.0);
            tickHook.SetSlowdown(env, modules.settings.slowdown ? modules.settings.itemSpeedPercent / 100.0F : 0.2F);
            tickHook.SetBlockhit(modules.settings.blockhit);
            tickHook.SetXray(env, modules.settings.xray);
            modules.SetXray(env, modules.settings.xray);
            tickHook.SetOutgoing(env, modules.settings.criticals || modules.settings.positionOffset ||
                                      modules.settings.freecam);
        }
    }
    Report("ImGui ready on the Minecraft window; press Insert\r\n");
    return true;
}

void DrawMenu() noexcept {
    JNIEnv* const env = CurrentEnv();
    MinecraftSnapshot state;
    const bool read = env && sdk.Read(env, state);
    if (state.hasPlayer && !reportedPlayer) {
        reportedPlayer = true;
        Report("Minecraft SDK: read local player fields\r\n");
    }

    ImGui::SetNextWindowSize(ImVec2(380, 404), ImGuiCond_FirstUseEver);
    bool keepOpen = true;
    if (ImGui::Begin("Hitler | Vanilla 1.8.9", &keepOpen)) {
        ImGui::TextUnformatted("Insert or Escape: close");
        ImGui::Separator();
        if (!read) {
            ImGui::TextUnformatted("Minecraft state unavailable");
        } else if (!state.hasWorld || !state.hasPlayer) {
            ImGui::TextUnformatted("No local player. Join a world to see player data.");
        } else {
            ImGui::Text("Position: %.2f / %.2f / %.2f", state.player.x, state.player.y, state.player.z);
            ImGui::Text("Yaw %.1f  Pitch %.1f", state.player.yaw, state.player.pitch);
            ImGui::Text("On ground: %s", state.player.onGround ? "yes" : "no");
        }
        if (tickHook.installed()) {
            ImGui::Separator();
            ImGui::Checkbox("Sprint", &modules.settings.sprint);
            ImGui::Checkbox("Break Delay", &modules.settings.breakDelay);
            ImGui::Checkbox("Sens", &modules.settings.sens);
            ImGui::Checkbox("Fast mine", &modules.settings.fastMine);
            ImGui::Checkbox("Triggerbot", &modules.settings.triggerbot);
            ImGui::Checkbox("Autoclicker", &modules.settings.autoClicker);
            if (modules.settings.autoClicker) {
                float cps = modules.settings.halfClicksPerSecond / 2.0F;
                if (ImGui::SliderFloat("Autoclicker CPS", &cps, 2.0F, 15.0F, "%.1f")) {
                    modules.settings.halfClicksPerSecond = static_cast<int>(cps * 2.0F + 0.5F);
                }
            }
            ImGui::Checkbox("Status", &modules.settings.status);
            ImGui::Checkbox("Aimbot", &modules.settings.aimbot);
            if (modules.settings.aimbot) {
                float speed = modules.settings.halfAimDegrees / 2.0F;
                if (ImGui::SliderFloat("Aimbot speed", &speed, 0.5F, 10.0F, "%.1f")) {
                    modules.settings.halfAimDegrees = static_cast<int>(speed * 2.0F + 0.5F);
                }
            }
            if (ImGui::Checkbox("Keepsprint", &modules.settings.keepSprint) && env) {
                tickHook.SetKeepSprint(env, modules.settings.keepSprint);
            }
            if (ImGui::Button("External radar")) radar.Open();
            bool reachChanged = ImGui::Checkbox("Reach", &modules.settings.reach);
            if (modules.settings.reach) {
                float distance = modules.settings.reachTenths / 10.0F;
                if (ImGui::SliderFloat("Reach distance", &distance, 3.0F, 4.0F, "%.1f")) {
                    modules.settings.reachTenths = static_cast<int>(distance * 10.0F + 0.5F);
                    reachChanged = true;
                }
            }
            if (reachChanged && env) {
                tickHook.SetReach(env, modules.settings.reach ? modules.settings.reachTenths / 10.0 : 3.0);
            }
            bool velocityChanged = ImGui::Checkbox("Velocity", &modules.settings.velocity);
            if (modules.settings.velocity) {
                if (ImGui::SliderInt("Velocity percent", &modules.settings.velocityPercent, 0, 100, "%d%%")) {
                    modules.settings.velocityPercent = 5 * ((modules.settings.velocityPercent + 2) / 5);
                    velocityChanged = true;
                }
            }
            if (velocityChanged && env) {
                tickHook.SetVelocity(env, modules.settings.velocity ? modules.settings.velocityPercent / 100.0 : 1.0);
            }
            bool slowdownChanged = ImGui::Checkbox("SlowDown", &modules.settings.slowdown);
            if (modules.settings.slowdown) {
                if (ImGui::SliderInt("Item speed", &modules.settings.itemSpeedPercent, 0, 100, "%d%%")) {
                    modules.settings.itemSpeedPercent = 5 * ((modules.settings.itemSpeedPercent + 2) / 5);
                    slowdownChanged = true;
                }
            }
            if (slowdownChanged && env) {
                tickHook.SetSlowdown(env, modules.settings.slowdown ? modules.settings.itemSpeedPercent / 100.0F : 0.2F);
            }
            if (ImGui::Checkbox("Blockhit", &modules.settings.blockhit)) {
                tickHook.SetBlockhit(modules.settings.blockhit);
            }
            if (ImGui::Checkbox("Xray", &modules.settings.xray) && env) {
                tickHook.SetXray(env, modules.settings.xray);
                modules.SetXray(env, modules.settings.xray);
            }
            const bool criticalsChanged = ImGui::Checkbox("Criticals", &modules.settings.criticals);
            const bool offsetChanged = ImGui::Checkbox("o (Position Offset)", &modules.settings.positionOffset);
            bool freecam = modules.settings.freecam;
            const bool freecamChanged = ImGui::Checkbox("Freecam", &freecam);
            if (freecamChanged && env) {
                modules.SetFreecam(env, freecam);
                tickHook.SetFreecamPlayer(env, modules.FreecamPlayer());
            }
            if ((criticalsChanged || offsetChanged || freecamChanged) && env) {
                tickHook.SetOutgoing(env, modules.settings.criticals || modules.settings.positionOffset ||
                                          modules.settings.freecam);
            }
        }
        if (ImGui::Button("Back")) keepOpen = false;
        ImGui::SameLine();
        if (ImGui::Button("Disable / Destruct")) {
            RequestStop();
            keepOpen = false;
        }
        ImGui::SameLine();
        if (ImGui::Button("ProMcHacks")) {
            ShellExecuteW(gameWindow.load(), L"open",
                          L"https://www.youtube.com/channel/UCW8Vn9o4rAxIBDAwb7C5VlQ/videos",
                          nullptr, nullptr, SW_SHOWNORMAL);
        }
    }
    ImGui::End();
    if (!keepOpen) SetMenuOpen(false);
}

BOOL WINAPI OnSwap(HDC dc) noexcept {
    const OwnerCallback callback;
    const HGLRC context = wglGetCurrentContext();
    const HWND hwnd = WindowFromDC(dc);
    if (!context || !hwnd || wglGetCurrentDC() != dc ||
        GetWindowThreadProcessId(hwnd, nullptr) != GetCurrentThreadId()) {
        return hook.original()(dc);
    }

    HWND active = gameWindow.load();
    if (!active && hwnd != failedWindow) {
        if (InitializeGui(hwnd, dc, context)) {
            active = hwnd;
        } else {
            failedWindow = hwnd;
            Report("ImGui initialization failed on the Minecraft window\r\n");
        }
    }
    if (active == hwnd && renderContext == context) {
        if (JNIEnv* const env = CurrentEnv()) pauseMenu.Update(env, sdk);
        if (pauseMenu.OpenedStats()) RequestStop();
        if (menuOpen && (insertPressed || escapePressed || (menuFromPause && !pauseMenu.Visible()))) {
            SetMenuOpen(false);
        } else if (!menuOpen && (insertPressed || (pauseButtonPressed && pauseMenu.Visible()))) {
            if (SetMenuOpen(true) && pauseButtonPressed && pauseMenu.Visible()) {
                menuFromPause = true;
                Report("Vanilla pause menu: Hitler button opened the overlay\r\n");
            }
        }
        insertPressed = escapePressed = pauseButtonPressed = false;
        ImGui_ImplOpenGL2_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();
        if (menuOpen) {
            DrawMenu();
        } else {
            ImGui::GetForegroundDrawList()->AddText(ImVec2(8, 8), IM_COL32(255, 255, 255, 220),
                                                   "MinecraftNative [Insert]");
        }
        ImGui::Render();
        ImGui_ImplOpenGL2_RenderDrawData(ImGui::GetDrawData());
    }
    return hook.original()(dc);
}

jobject GetDisplayMonitor(JNIEnv* env) noexcept {
    const jclass type = env->FindClass("org/lwjgl/opengl/GlobalLock");
    if (env->ExceptionCheck()) { env->ExceptionClear(); return nullptr; }
    if (!type) return nullptr;
    const jfieldID field = env->GetStaticFieldID(type, "lock", "Ljava/lang/Object;");
    jobject monitor = field ? env->GetStaticObjectField(type, field) : nullptr;
    env->DeleteLocalRef(type);
    if (env->ExceptionCheck()) { env->ExceptionClear(); return nullptr; }
    return monitor;
}

} // namespace

bool InstallOverlay(JavaVM* vm, JNIEnv* env, jvmtiEnv* jvmti) noexcept {
    const HMODULE lwjgl = GetModuleHandleW(sizeof(void*) == 8 ? L"lwjgl64.dll" : L"lwjgl.dll");
    if (!lwjgl || !sdk.Initialize(env) || !pauseMenu.Initialize(env) || !modules.Initialize(env)) {
        modules.Release(env);
        pauseMenu.Release(env);
        sdk.Release(env);
        Report("Overlay requires LWJGL 2 and the Vanilla 1.8.9 class mappings\r\n");
        return false;
    }

    javaVm = vm;
    instrumentation = jvmti;
    reportedPlayer = false;
    reportedTick = false;
    failedWindow = nullptr;
    shutdownMessage = RegisterWindowMessageW(L"MinecraftNative.ShutdownOverlay.1");
    lwjglMonitor = GetDisplayMonitor(env);
    bool installed = false;
    if (shutdownMessage && lwjglMonitor && env->MonitorEnter(lwjglMonitor) == JNI_OK) {
        installed = hook.Install(lwjgl, OnSwap);
        env->MonitorExit(lwjglMonitor);
    }
    if (!installed) {
        if (env->ExceptionCheck()) env->ExceptionClear();
        if (lwjglMonitor) env->DeleteLocalRef(lwjglMonitor);
        lwjglMonitor = nullptr;
        modules.Release(env);
        pauseMenu.Release(env);
        sdk.Release(env);
        return false;
    }
    Report("LWJGL SwapBuffers hook installed\r\n");
    return true;
}

bool RemoveOverlay(JNIEnv* env) noexcept {
    // Display.swapBuffers holds this monitor until after the native swap returns.
    if (env->MonitorEnter(lwjglMonitor) != JNI_OK) return false;
    const bool removed = hook.Remove(OnSwap);
    const HWND hwnd = gameWindow.load();
    const bool unlocked = env->MonitorExit(lwjglMonitor) == JNI_OK;
    if (!removed || !unlocked) return false;
    if (hwnd) {
        // Do not hold the Java monitor while waiting for the window's owner thread.
        const ULONGLONG deadline = GetTickCount64() + 5000;
        DWORD_PTR result = 0;
        do {
            const ULONGLONG now = GetTickCount64();
            if (now >= deadline ||
                !SendMessageTimeoutW(hwnd, shutdownMessage, 0, 0, SMTO_BLOCK | SMTO_ABORTIFHUNG,
                                     static_cast<UINT>(deadline - now), &result)) return false;
            if (result == 2) Sleep(1);
        } while (result == 2);
        if (gameWindow.load() != nullptr || result != 1) return false;
    }
    if (tickHook.installed()) return false;

    env->DeleteLocalRef(lwjglMonitor);
    lwjglMonitor = nullptr;
    if (!pauseMenu.RemoveButton(env)) return false;
    pauseMenu.Release(env);
    modules.Release(env);
    sdk.Release(env);
    javaVm = nullptr;
    instrumentation = nullptr;
    return true;
}

} // namespace minecraft_native
