#pragma once

#include <jni.h>

namespace minecraft_native {

struct GameMappings;

struct LocalPlayerSnapshot {
    double x, y, z;
    float yaw, pitch;
    bool onGround;
};

struct MinecraftSnapshot {
    bool hasWorld = false;
    bool hasPlayer = false;
    LocalPlayerSnapshot player{};
};

class EntityPlayerSP {
public:
    bool Resolve(JNIEnv* env, jclass type, const GameMappings& mapping) noexcept;
    bool Read(JNIEnv* env, jobject player, LocalPlayerSnapshot& snapshot) const noexcept;

private:
    jfieldID x_ = nullptr;
    jfieldID y_ = nullptr;
    jfieldID z_ = nullptr;
    jfieldID yaw_ = nullptr;
    jfieldID pitch_ = nullptr;
    jfieldID onGround_ = nullptr;
};

class MinecraftSdk {
public:
    bool Initialize(JNIEnv* env) noexcept;
    void Release(JNIEnv* env) noexcept;
    bool Read(JNIEnv* env, MinecraftSnapshot& snapshot) const noexcept;
    jobject CurrentScreen(JNIEnv* env) const noexcept;
    bool WantsMouseGrab(JNIEnv* env) const noexcept;
    bool ReadMouseGrab(JNIEnv* env, bool& grabbed) const noexcept;
    bool SetMouseGrab(JNIEnv* env, bool grabbed) const noexcept;

private:
    jclass minecraft_ = nullptr;
    jclass mouse_ = nullptr;
    jmethodID instance_ = nullptr;
    jmethodID isGrabbed_ = nullptr;
    jmethodID setGrabbed_ = nullptr;
    jfieldID world_ = nullptr;
    jfieldID player_ = nullptr;
    jfieldID gameHasFocus_ = nullptr;
    jfieldID currentScreen_ = nullptr;
    EntityPlayerSP playerFields_;
};

} // namespace minecraft_native
