#pragma once

#include <jni.h>

namespace minecraft_native {

class MinecraftSdk;

class PauseMenu {
public:
    bool Initialize(JNIEnv* env) noexcept;
    void Release(JNIEnv* env) noexcept;
    void Update(JNIEnv* env, const MinecraftSdk& sdk) noexcept;
    bool RemoveButton(JNIEnv* env) noexcept;
    bool Visible() const noexcept { return width_ > 0 && height_ > 0; }
    bool OpenedStats() const noexcept { return openedStats_; }
    bool HitTest(int x, int y, int clientWidth, int clientHeight) const noexcept;

private:
    jclass pause_ = nullptr;
    jclass stats_ = nullptr;
    jclass buttonClass_ = nullptr;
    jmethodID newButton_ = nullptr;
    jmethodID add_ = nullptr;
    jmethodID remove_ = nullptr;
    jmethodID contains_ = nullptr;
    jfieldID screenWidth_ = nullptr;
    jfieldID screenHeight_ = nullptr;
    jfieldID buttons_ = nullptr;
    jfieldID xField_ = nullptr;
    jfieldID yField_ = nullptr;
    jobject list_ = nullptr;
    jobject button_ = nullptr;
    jint width_ = 0;
    jint height_ = 0;
    jint x_ = 0;
    jint y_ = 0;
    bool openedStats_ = false;
};

} // namespace minecraft_native
