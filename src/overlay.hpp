#pragma once

#include <jni.h>
#include <jvmti.h>

namespace minecraft_native {

bool InstallOverlay(JavaVM* vm, JNIEnv* env, jvmtiEnv* jvmti) noexcept;
bool RemoveOverlay(JNIEnv* env) noexcept;

} // namespace minecraft_native
