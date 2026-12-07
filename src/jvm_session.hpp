#pragma once

#include <jni.h>
#include <jvmti.h>

#include "minecraft_native/runtime.hpp"

namespace minecraft_native {

// Open, use and close this session on the same worker thread.
class JvmSession {
public:
    JvmSession() = default;
    ~JvmSession();
    JvmSession(const JvmSession&) = delete;
    JvmSession& operator=(const JvmSession&) = delete;

    RuntimeStatus Open() noexcept;
    RuntimeStatus Close() noexcept;

    JavaVM* vm() const noexcept { return vm_; }
    JNIEnv* jni() const noexcept { return jni_; }
    jvmtiEnv* jvmti() const noexcept { return jvmti_; }

private:
    JavaVM* vm_ = nullptr;
    JNIEnv* jni_ = nullptr;
    jvmtiEnv* jvmti_ = nullptr;
    bool attachedHere_ = false;
};

} // namespace minecraft_native
