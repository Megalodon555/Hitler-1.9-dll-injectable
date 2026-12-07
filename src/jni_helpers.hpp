#pragma once

#include "mappings.hpp"

#include <jni.h>

namespace minecraft_native {

inline bool CheckJni(JNIEnv* env) noexcept {
    if (!env->ExceptionCheck()) return true;
    env->ExceptionClear();
    return false;
}

class LocalFrame {
public:
    explicit LocalFrame(JNIEnv* env) noexcept : env_(env), pushed_(env->PushLocalFrame(16) == JNI_OK) {}
    ~LocalFrame() { if (pushed_) env_->PopLocalFrame(nullptr); }
    LocalFrame(const LocalFrame&) = delete;
    LocalFrame& operator=(const LocalFrame&) = delete;
    explicit operator bool() const noexcept { return pushed_; }

private:
    JNIEnv* const env_;
    const bool pushed_;
};

inline jfieldID Field(JNIEnv* env, jclass type, MemberMapping member) noexcept {
    const jfieldID field = env->GetFieldID(type, member.name, member.signature);
    return CheckJni(env) ? field : nullptr;
}

inline jfieldID StaticField(JNIEnv* env, jclass type, MemberMapping member) noexcept {
    const jfieldID field = env->GetStaticFieldID(type, member.name, member.signature);
    return CheckJni(env) ? field : nullptr;
}

inline jmethodID Method(JNIEnv* env, jclass type, MemberMapping member) noexcept {
    const jmethodID method = env->GetMethodID(type, member.name, member.signature);
    return CheckJni(env) ? method : nullptr;
}

inline jmethodID StaticMethod(JNIEnv* env, jclass type, MemberMapping member) noexcept {
    const jmethodID method = env->GetStaticMethodID(type, member.name, member.signature);
    return CheckJni(env) ? method : nullptr;
}

} // namespace minecraft_native
