#include "pause_menu.hpp"
#include "diagnostics.hpp"
#include "game_sdk.hpp"
#include "jni_helpers.hpp"

#include <algorithm>

namespace minecraft_native {
namespace {

constexpr jint buttonId = 8; // This ID has no action in Vanilla GuiIngameMenu.
constexpr jint buttonWidth = 98;
constexpr jint buttonHeight = 20;

} // namespace

bool PauseMenu::Initialize(JNIEnv* env) noexcept {
    const LocalFrame frame(env);
    if (!CheckJni(env) || !frame) return false;
    const auto& mapping = notch189Pause;
    const jclass screen = env->FindClass(mapping.screenClass);
    if (!CheckJni(env) || !screen) return false;
    const jclass pause = env->FindClass(mapping.pauseClass);
    if (!CheckJni(env) || !pause) return false;
    const jclass stats = env->FindClass(notch189Stats);
    if (!CheckJni(env) || !stats) return false;
    const jclass button = env->FindClass(mapping.buttonClass);
    if (!CheckJni(env) || !button) return false;
    const jclass list = env->FindClass("java/util/List");
    if (!CheckJni(env) || !list) return false;

    screenWidth_ = Field(env, screen, mapping.width);
    screenHeight_ = Field(env, screen, mapping.height);
    buttons_ = Field(env, screen, mapping.buttons);
    xField_ = Field(env, button, mapping.buttonX);
    yField_ = Field(env, button, mapping.buttonY);
    newButton_ = Method(env, button, mapping.buttonConstructor);
    add_ = Method(env, list, {"add", "(Ljava/lang/Object;)Z"});
    remove_ = Method(env, list, {"remove", "(Ljava/lang/Object;)Z"});
    contains_ = Method(env, list, {"contains", "(Ljava/lang/Object;)Z"});
    if (!screenWidth_ || !screenHeight_ || !buttons_ || !xField_ || !yField_ || !newButton_ ||
        !add_ || !remove_ || !contains_) {
        return false;
    }

    pause_ = static_cast<jclass>(env->NewGlobalRef(pause));
    if (!CheckJni(env) || !pause_) return false;
    stats_ = static_cast<jclass>(env->NewGlobalRef(stats));
    if (!CheckJni(env) || !stats_) return false;
    buttonClass_ = static_cast<jclass>(env->NewGlobalRef(button));
    return CheckJni(env) && buttonClass_;
}

bool PauseMenu::RemoveButton(JNIEnv* env) noexcept {
    width_ = height_ = 0;
    if (list_ && button_) {
        env->CallBooleanMethod(list_, remove_, button_);
        if (!CheckJni(env)) return false;
    }
    if (button_) env->DeleteGlobalRef(button_);
    if (list_) env->DeleteGlobalRef(list_);
    button_ = list_ = nullptr;
    return true;
}

void PauseMenu::Release(JNIEnv* env) noexcept {
    if (button_) env->DeleteGlobalRef(button_);
    if (list_) env->DeleteGlobalRef(list_);
    if (pause_) env->DeleteGlobalRef(pause_);
    if (stats_) env->DeleteGlobalRef(stats_);
    if (buttonClass_) env->DeleteGlobalRef(buttonClass_);
    *this = {};
}

void PauseMenu::Update(JNIEnv* env, const MinecraftSdk& sdk) noexcept {
    width_ = height_ = 0;
    openedStats_ = false;
    if (env->ExceptionCheck()) return;
    const LocalFrame frame(env);
    if (!CheckJni(env) || !frame) return;
    const jobject screen = sdk.CurrentScreen(env);
    openedStats_ = list_ && screen && env->IsInstanceOf(screen, stats_);
    const jobject buttons = screen && env->IsInstanceOf(screen, pause_)
        ? env->GetObjectField(screen, buttons_) : nullptr;
    if (!CheckJni(env)) return;
    if (!buttons) {
        RemoveButton(env);
        return;
    }
    if (list_ && !env->IsSameObject(list_, buttons) && !RemoveButton(env)) return;

    const jint width = env->GetIntField(screen, screenWidth_);
    const jint height = env->GetIntField(screen, screenHeight_);
    if (!CheckJni(env) || width < buttonWidth || height < buttonHeight) return;
    // Place it under the last Vanilla row without changing the existing buttons.
    const jint x = (width - buttonWidth) / 2;
    const jint y = std::min(height / 4 + 128, height - buttonHeight);
    bool present = false;
    if (button_) {
        present = env->CallBooleanMethod(buttons, contains_, button_) == JNI_TRUE;
        if (!CheckJni(env)) return;
    }
    if (!button_) {
        const jstring caption = env->NewStringUTF("Hitler");
        if (!CheckJni(env) || !caption) return;
        const jobject created = env->NewObject(buttonClass_, newButton_, buttonId, x, y,
                                               buttonWidth, buttonHeight, caption);
        if (!CheckJni(env) || !created) return;
        list_ = env->NewGlobalRef(buttons);
        if (!CheckJni(env) || !list_) return;
        button_ = env->NewGlobalRef(created);
        if (!CheckJni(env) || !button_) {
            env->DeleteGlobalRef(list_);
            list_ = nullptr;
            return;
        }
    }
    if (x != x_ || y != y_) {
        env->SetIntField(button_, xField_, x);
        env->SetIntField(button_, yField_, y);
        if (!CheckJni(env)) return;
    }
    if (!present) {
        const bool added = env->CallBooleanMethod(buttons, add_, button_) == JNI_TRUE;
        if (!CheckJni(env) || !added) return;
        Report("Vanilla pause menu: Hitler button added\r\n");
    }
    width_ = width;
    height_ = height;
    x_ = x;
    y_ = y;
}

bool PauseMenu::HitTest(int x, int y, int clientWidth, int clientHeight) const noexcept {
    if (!Visible() || clientWidth <= 0 || clientHeight <= 0 || x < 0 || y < 0 ||
        x >= clientWidth || y >= clientHeight) {
        return false;
    }
    const auto scaledX = static_cast<long long>(x) * width_ / clientWidth;
    const auto scaledY = static_cast<long long>(y) * height_ / clientHeight;
    return scaledX >= x_ && scaledX < x_ + buttonWidth && scaledY >= y_ && scaledY < y_ + buttonHeight;
}

} // namespace minecraft_native
