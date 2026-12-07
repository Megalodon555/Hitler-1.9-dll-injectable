#pragma once

#include <jni.h>
#include <jvmti.h>
#include <array>

namespace minecraft_native {

// Installation and removal must both run on the Minecraft client thread.
class TickHook {
public:
    using Handler = void (*)(JNIEnv*) noexcept;
    using PacketHandler = void (*)(JNIEnv*, jobject, jobject) noexcept;

    bool Install(JNIEnv* env, jvmtiEnv* jvmti, Handler handler, PacketHandler packets) noexcept;
    bool Remove(JNIEnv* env) noexcept;
    void SetKeepSprint(JNIEnv* env, bool enabled) noexcept;
    void SetReach(JNIEnv* env, double distance) noexcept;
    void SetVelocity(JNIEnv* env, double multiplier) noexcept;
    void SetSlowdown(JNIEnv* env, float multiplier) noexcept;
    void SetBlockhit(bool enabled) noexcept;
    void SetXray(JNIEnv* env, bool enabled) noexcept;
    void SetOutgoing(JNIEnv* env, bool enabled) noexcept;
    void SetFreecamPlayer(JNIEnv* env, jobject player) noexcept;
    bool installed() const noexcept { return applied_.front(); }

private:
    static void JNICALL OnClassFileLoad(jvmtiEnv* jvmti, JNIEnv* env, jclass type,
                                        jobject loader, const char* name, jobject domain,
                                        jint length, const unsigned char* bytes,
                                        jint* outputLength, unsigned char** output) noexcept;

    jvmtiEnv* jvmti_ = nullptr;
    std::array<jclass, 7> targets_{};
    std::array<bool, 7> applied_{};
    jclass bridge_ = nullptr;
    jfieldID enabled_ = nullptr;
    jfieldID keepSprint_ = nullptr;
    jfieldID reach_ = nullptr;
    jfieldID velocity_ = nullptr;
    jfieldID slowdown_ = nullptr;
    jfieldID xray_ = nullptr;
    jobject ores_ = nullptr;
    jfieldID packetOwner_ = nullptr;
    jfieldID freecamPlayer_ = nullptr;
};

} // namespace minecraft_native
