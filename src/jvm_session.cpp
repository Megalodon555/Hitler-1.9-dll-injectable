#include "jvm_session.hpp"

#include <windows.h>

namespace minecraft_native {

JvmSession::~JvmSession() {
    Close();
}

RuntimeStatus JvmSession::Open() noexcept {
    const HMODULE jvmModule = GetModuleHandleW(L"jvm.dll");
    if (!jvmModule) {
        return RuntimeStatus::JvmModuleNotLoaded;
    }

    const auto getCreatedVms = reinterpret_cast<decltype(&JNI_GetCreatedJavaVMs)>(
        GetProcAddress(jvmModule, "JNI_GetCreatedJavaVMs"));
    if (!getCreatedVms) {
        return RuntimeStatus::JvmEntryPointMissing;
    }

    jsize vmCount = 0;
    if (getCreatedVms(&vm_, 1, &vmCount) != JNI_OK) {
        return RuntimeStatus::JvmQueryFailed;
    }
    if (vmCount == 0 || !vm_) {
        return RuntimeStatus::NoCreatedVm;
    }

    void* environment = nullptr;
    const jint jniResult = vm_->GetEnv(&environment, JNI_VERSION_1_8);
    if (jniResult == JNI_EDETACHED) {
        if (vm_->AttachCurrentThreadAsDaemon(&environment, nullptr) != JNI_OK) {
            return RuntimeStatus::ThreadAttachFailed;
        }
        attachedHere_ = true;
    } else if (jniResult != JNI_OK) {
        return RuntimeStatus::JniEnvironmentUnavailable;
    }

    jni_ = static_cast<JNIEnv*>(environment);
    if (!jni_) {
        return RuntimeStatus::JniEnvironmentUnavailable;
    }

    environment = nullptr;
    if (vm_->GetEnv(&environment, JVMTI_VERSION_1_2) != JNI_OK || !environment) {
        return RuntimeStatus::JvmtiUnavailable;
    }
    jvmti_ = static_cast<jvmtiEnv*>(environment);
    return RuntimeStatus::Ok;
}

RuntimeStatus JvmSession::Close() noexcept {
    RuntimeStatus status = RuntimeStatus::Ok;
    if (jvmti_ && jvmti_->DisposeEnvironment() != JVMTI_ERROR_NONE) {
        status = RuntimeStatus::JvmtiDisposeFailed;
    }
    if (attachedHere_ && vm_->DetachCurrentThread() != JNI_OK) {
        status = RuntimeStatus::ThreadDetachFailed;
    }

    jvmti_ = nullptr;
    jni_ = nullptr;
    attachedHere_ = false;
    vm_ = nullptr;
    return status;
}

} // namespace minecraft_native
