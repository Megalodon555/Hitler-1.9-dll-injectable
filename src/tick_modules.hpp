#pragma once

#include <chrono>
#include <array>
#include <random>
#include <jni.h>

namespace minecraft_native {

struct RadarSnapshot;

struct ModuleSettings {
    bool sprint = true;
    bool keepSprint = true;
    bool breakDelay = false;
    bool sens = false;
    bool fastMine = false;
    bool triggerbot = false;
    bool autoClicker = false;
    bool aimbot = false;
    bool status = false;
    bool reach = false;
    bool velocity = false;
    bool slowdown = false;
    bool blockhit = true;
    bool xray = false;
    bool criticals = false;
    bool positionOffset = false;
    bool freecam = false;
    int halfClicksPerSecond = 18;
    int halfAimDegrees = 1;
    int reachTenths = 32;
    int velocityPercent = 90;
    int itemSpeedPercent = 25;
};

class TickModules {
public:
    bool Initialize(JNIEnv* env) noexcept;
    void Run(JNIEnv* env, RadarSnapshot* radar) noexcept;
    bool Reset(JNIEnv* env) noexcept;
    bool SetXray(JNIEnv* env, bool enabled) noexcept;
    bool SetFreecam(JNIEnv* env, bool enabled) noexcept;
    jobject FreecamPlayer() const noexcept { return settings.freecam ? cameraPlayer_ : nullptr; }
    void Outgoing(JNIEnv* env, jobject manager, jobject packet) noexcept;
    void Release(JNIEnv* env) noexcept;
    ModuleSettings settings;

private:
    void SetSensitivity(JNIEnv* env, jobject options, bool reduce) noexcept;
    void SetHaste(JNIEnv* env, jobject player, bool apply) noexcept;
    bool KeyDown(JNIEnv* env, jobject options, jfieldID binding) const noexcept;
    void Attack(JNIEnv* env, jobject game) const noexcept;
    void Aim(JNIEnv* env, jobject world, jobject player) const noexcept;
    void ReadRadar(JNIEnv* env, jobject world, jobject player, RadarSnapshot& radar) const noexcept;
    bool InitializeReleaseUse(JNIEnv* env, jclass player) noexcept;
    bool InitializePackets(JNIEnv* env, jclass player) noexcept;
    bool InitializeFreecam(JNIEnv* env, jclass player, jclass options) noexcept;
    bool StopFreecam(JNIEnv* env) noexcept;
    void Fly(JNIEnv* env, jobject options) noexcept;
    void ReleaseUseItem(JNIEnv* env, jobject player) const noexcept;
    jobject PositionPacket(JNIEnv* env, jobject player, bool look) const noexcept;

    jclass minecraft_ = nullptr;
    jclass effect_ = nullptr;
    jclass diggingPacket_ = nullptr;
    jclass positionPacket_ = nullptr, positionLookPacket_ = nullptr;
    std::array<jclass, 5> freecamBlocked_{};
    jobject releaseAction_ = nullptr, origin_ = nullptr, down_ = nullptr;
    jobject attackAction_ = nullptr;
    jclass otherPlayer_ = nullptr;
    jobject cameraPlayer_ = nullptr, cameraWorld_ = nullptr, cameraBody_ = nullptr;
    jint bodyId_ = 0;
    jdouble cameraX_ = 0, cameraY_ = 0, cameraZ_ = 0;
    jfloat cameraFactor_ = 0;
    jboolean cameraNoClip_ = JNI_FALSE, cameraFlying_ = JNI_FALSE;
    jmethodID instance_ = nullptr, isKeyDown_ = nullptr, setSprint_ = nullptr;
    jmethodID effectConstructor_ = nullptr, addEffect_ = nullptr, removeEffect_ = nullptr, equippedItem_ = nullptr;
    jmethodID alive_ = nullptr, invisible_ = nullptr, usingItem_ = nullptr, click_ = nullptr;
    jmethodID size_ = nullptr, get_ = nullptr, distanceSquared_ = nullptr, distance_ = nullptr, canSee_ = nullptr;
    jmethodID name_ = nullptr;
    jmethodID reloadChunks_ = nullptr;
    jmethodID blocking_ = nullptr, getNetworkManager_ = nullptr, sendPacket_ = nullptr, diggingConstructor_ = nullptr;
    jmethodID positionConstructor_ = nullptr, positionLookConstructor_ = nullptr, useAction_ = nullptr, getBounds_ = nullptr;
    jmethodID otherPlayerConstructor_ = nullptr, profile_ = nullptr, clonePlayer_ = nullptr, copyLocation_ = nullptr,
              entityId_ = nullptr, findEntity_ = nullptr, addEntity_ = nullptr, removeEntity_ = nullptr, setLocation_ = nullptr;
    jfieldID player_ = nullptr, world_ = nullptr, currentScreen_ = nullptr;
    jfieldID options_ = nullptr, controller_ = nullptr, mouseOver_ = nullptr, hitEntity_ = nullptr;
    jfieldID forward_ = nullptr, attack_ = nullptr, sensitivity_ = nullptr, breakDelay_ = nullptr;
    jfieldID age_ = nullptr, clickCounter_ = nullptr;
    jfieldID playerEntities_ = nullptr, x_ = nullptr, z_ = nullptr, yaw_ = nullptr;
    jfieldID handler_ = nullptr;
    jfieldID gamma_ = nullptr, renderGlobal_ = nullptr;
    jfieldID swinging_ = nullptr, headYaw_ = nullptr, pitch_ = nullptr, onGround_ = nullptr, minY_ = nullptr;
    jfieldID y_ = nullptr, noClip_ = nullptr, inWater_ = nullptr, factor_ = nullptr, capabilities_ = nullptr,
             allowFlying_ = nullptr, jump_ = nullptr, sneak_ = nullptr;
    std::array<jfieldID, 3> motion_{};

    jobject currentPlayer_ = nullptr;
    jobject hastePlayer_ = nullptr;
    bool sensitivityReduced_ = false;
    float previousSensitivity_ = 0.0F;
    bool fullBright_ = false;
    float previousGamma_ = 0.0F;
    int sinceAttack_ = 0;
    std::minstd_rand random_;
    std::chrono::steady_clock::time_point nextClick_{};
};

} // namespace minecraft_native
