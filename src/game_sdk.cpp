#include "game_sdk.hpp"
#include "jni_helpers.hpp"
#include "mappings.hpp"

namespace minecraft_native {

bool EntityPlayerSP::Resolve(JNIEnv* env, jclass type, const GameMappings& mapping) noexcept {
    x_ = Field(env, type, mapping.x);
    y_ = Field(env, type, mapping.y);
    z_ = Field(env, type, mapping.z);
    yaw_ = Field(env, type, mapping.yaw);
    pitch_ = Field(env, type, mapping.pitch);
    onGround_ = Field(env, type, mapping.onGround);
    return x_ && y_ && z_ && yaw_ && pitch_ && onGround_;
}

bool EntityPlayerSP::Read(JNIEnv* env, jobject player, LocalPlayerSnapshot& snapshot) const noexcept {
    snapshot = {env->GetDoubleField(player, x_), env->GetDoubleField(player, y_),
                env->GetDoubleField(player, z_), env->GetFloatField(player, yaw_),
                env->GetFloatField(player, pitch_), env->GetBooleanField(player, onGround_) == JNI_TRUE};
    return CheckJni(env);
}

bool MinecraftSdk::Initialize(JNIEnv* env) noexcept {
    const LocalFrame frame(env);
    if (!CheckJni(env) || !frame) return false;

    const auto& mapping = notch189;
    const jclass minecraft = env->FindClass(mapping.minecraftClass);
    if (!CheckJni(env) || !minecraft) return false;
    const jclass player = env->FindClass(mapping.localPlayerClass);
    if (!CheckJni(env) || !player) return false;
    const jclass mouse = env->FindClass("org/lwjgl/input/Mouse");
    if (!CheckJni(env) || !mouse) return false;

    instance_ = StaticMethod(env, minecraft, mapping.minecraftInstance);
    world_ = Field(env, minecraft, mapping.world);
    player_ = Field(env, minecraft, mapping.localPlayer);
    gameHasFocus_ = Field(env, minecraft, mapping.gameHasFocus);
    currentScreen_ = Field(env, minecraft, mapping.currentScreen);
    isGrabbed_ = StaticMethod(env, mouse, {"isGrabbed", "()Z"});
    setGrabbed_ = StaticMethod(env, mouse, {"setGrabbed", "(Z)V"});
    if (!instance_ || !world_ || !player_ || !gameHasFocus_ || !currentScreen_ || !isGrabbed_ || !setGrabbed_ ||
        !playerFields_.Resolve(env, player, mapping)) {
        return false;
    }

    minecraft_ = static_cast<jclass>(env->NewGlobalRef(minecraft));
    if (!CheckJni(env) || !minecraft_) return false;
    mouse_ = static_cast<jclass>(env->NewGlobalRef(mouse));
    return CheckJni(env) && mouse_;
}

jobject MinecraftSdk::CurrentScreen(JNIEnv* env) const noexcept {
    if (env->ExceptionCheck()) return nullptr;
    const jobject game = env->CallStaticObjectMethod(minecraft_, instance_);
    if (!CheckJni(env) || !game) return nullptr;
    const jobject screen = env->GetObjectField(game, currentScreen_);
    env->DeleteLocalRef(game);
    return CheckJni(env) ? screen : nullptr;
}

void MinecraftSdk::Release(JNIEnv* env) noexcept {
    if (mouse_) env->DeleteGlobalRef(mouse_);
    if (minecraft_) env->DeleteGlobalRef(minecraft_);
    *this = {};
}

bool MinecraftSdk::Read(JNIEnv* env, MinecraftSnapshot& snapshot) const noexcept {
    snapshot = {};
    if (env->ExceptionCheck()) return false;
    const LocalFrame frame(env);
    if (!CheckJni(env) || !frame) return false;

    const jobject game = env->CallStaticObjectMethod(minecraft_, instance_);
    if (!CheckJni(env) || !game) return false;
    snapshot.hasWorld = env->GetObjectField(game, world_) != nullptr;
    if (!CheckJni(env)) return false;
    const jobject player = env->GetObjectField(game, player_);
    if (!CheckJni(env)) return false;
    if (!player) return true;

    snapshot.hasPlayer = playerFields_.Read(env, player, snapshot.player);
    return snapshot.hasPlayer;
}

bool MinecraftSdk::WantsMouseGrab(JNIEnv* env) const noexcept {
    if (env->ExceptionCheck()) return false;
    const jobject game = env->CallStaticObjectMethod(minecraft_, instance_);
    if (!CheckJni(env) || !game) return false;
    const bool wantsGrab = env->GetBooleanField(game, gameHasFocus_) == JNI_TRUE;
    env->DeleteLocalRef(game);
    return CheckJni(env) && wantsGrab;
}

bool MinecraftSdk::ReadMouseGrab(JNIEnv* env, bool& grabbed) const noexcept {
    if (env->ExceptionCheck()) return false;
    grabbed = env->CallStaticBooleanMethod(mouse_, isGrabbed_) == JNI_TRUE;
    return CheckJni(env);
}

bool MinecraftSdk::SetMouseGrab(JNIEnv* env, bool grabbed) const noexcept {
    if (env->ExceptionCheck()) return false;
    env->CallStaticVoidMethod(mouse_, setGrabbed_, static_cast<jboolean>(grabbed ? JNI_TRUE : JNI_FALSE));
    return CheckJni(env);
}

} // namespace minecraft_native
