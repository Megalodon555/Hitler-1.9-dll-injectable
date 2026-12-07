#include "tick_modules.hpp"
#include "jni_helpers.hpp"
#include "radar_window.hpp"

#include <algorithm>
#include <cmath>

namespace minecraft_native {
namespace {

constexpr jint hasteId = 3; // Vanilla Potion.digSpeed.
constexpr double degrees = 180.0 / 3.14159265358979323846;

} // namespace

bool TickModules::Initialize(JNIEnv* env) noexcept {
    const LocalFrame frame(env);
    if (!CheckJni(env) || !frame) return false;
    const auto& map = notch189Tick;
    const auto find = [env](const char* name) {
        const jclass type = env->FindClass(name);
        return CheckJni(env) ? type : nullptr;
    };
    const jclass minecraft = find(notch189.minecraftClass);
    const jclass player = find(notch189.localPlayerClass);
    const jclass entity = find("pk");
    const jclass settingsClass = find(map.settingsClass);
    const jclass key = find(map.keyClass);
    const jclass controller = find(map.controllerClass);
    const jclass hit = find(map.hitClass);
    const jclass effect = find(map.effectClass);
    const jclass world = find(map.worldClass);
    const jclass list = find("java/util/List");
    const jclass renderer = find(notch189RenderGlobalClass);
    if (!minecraft || !player || !entity || !settingsClass || !key || !controller || !hit || !effect ||
        !world || !list || !renderer) return false;

    instance_ = StaticMethod(env, minecraft, notch189.minecraftInstance);
    player_ = Field(env, minecraft, notch189.localPlayer);
    world_ = Field(env, minecraft, notch189.world);
    currentScreen_ = Field(env, minecraft, notch189.currentScreen);
    options_ = Field(env, minecraft, map.settings);
    controller_ = Field(env, minecraft, map.controller);
    mouseOver_ = Field(env, minecraft, map.mouseOver);
    click_ = Method(env, minecraft, map.click);
    clickCounter_ = Field(env, minecraft, map.clickCounter);
    forward_ = Field(env, settingsClass, map.forward);
    attack_ = Field(env, settingsClass, map.attack);
    sensitivity_ = Field(env, settingsClass, map.sensitivity);
    isKeyDown_ = Method(env, key, map.isKeyDown);
    setSprint_ = Method(env, player, map.setSprint);
    breakDelay_ = Field(env, controller, map.breakDelay);
    hitEntity_ = Field(env, hit, map.hitEntity);
    effectConstructor_ = Method(env, effect, map.effectConstructor);
    addEffect_ = Method(env, player, map.addEffect);
    removeEffect_ = Method(env, player, map.removeEffect);
    equippedItem_ = Method(env, player, map.equippedItem);
    alive_ = Method(env, entity, map.alive);
    invisible_ = Method(env, entity, map.invisible);
    age_ = Field(env, entity, map.age);
    usingItem_ = Method(env, player, map.usingItem);
    playerEntities_ = Field(env, world, map.playerEntities);
    distanceSquared_ = Method(env, entity, map.distanceSquared);
    distance_ = Method(env, entity, map.distance);
    canSee_ = Method(env, player, map.canSee);
    size_ = Method(env, list, {"size", "()I"});
    get_ = Method(env, list, {"get", "(I)Ljava/lang/Object;"});
    x_ = Field(env, entity, notch189.x);
    z_ = Field(env, entity, notch189.z);
    yaw_ = Field(env, entity, notch189.yaw);
    name_ = Method(env, entity, {"e_", "()Ljava/lang/String;"});
    gamma_ = Field(env, settingsClass, notch189Gamma);
    renderGlobal_ = Field(env, minecraft, notch189RenderGlobal);
    reloadChunks_ = Method(env, renderer, notch189ReloadChunks);
    if (!instance_ || !player_ || !world_ || !currentScreen_ || !options_ || !controller_ || !mouseOver_ ||
        !click_ || !clickCounter_ || !forward_ || !attack_ || !sensitivity_ || !isKeyDown_ || !setSprint_ ||
        !breakDelay_ || !hitEntity_ || !effectConstructor_ || !addEffect_ || !removeEffect_ ||
        !equippedItem_ || !alive_ || !invisible_ || !age_ || !usingItem_ || !playerEntities_ ||
        !distanceSquared_ || !distance_ || !canSee_ || !size_ || !get_ || !x_ || !z_ || !yaw_ || !name_ ||
        !gamma_ || !renderGlobal_ || !reloadChunks_) return false;

    minecraft_ = static_cast<jclass>(env->NewGlobalRef(minecraft));
    if (!CheckJni(env) || !minecraft_) return false;
    effect_ = static_cast<jclass>(env->NewGlobalRef(effect));
    random_.seed(static_cast<unsigned int>(std::chrono::steady_clock::now().time_since_epoch().count()));
    return CheckJni(env) && effect_ && InitializeReleaseUse(env, player) && InitializePackets(env, player) &&
        InitializeFreecam(env, player, settingsClass);
}

bool TickModules::InitializeFreecam(JNIEnv* env, jclass player, jclass options) noexcept {
    const LocalFrame frame(env);
    if (!CheckJni(env) || !frame) return false;
    const jclass other = env->FindClass(notch189OtherPlayer);
    if (!CheckJni(env) || !other) return false;
    const jclass world = env->FindClass(notch189WorldClient);
    if (!CheckJni(env) || !world) return false;
    const jclass capabilities = env->FindClass(notch189Capabilities);
    if (!CheckJni(env) || !capabilities) return false;
    otherPlayerConstructor_ = Method(env, other, notch189OtherPlayerConstructor);
    profile_ = Method(env, player, notch189Profile);
    clonePlayer_ = Method(env, other, notch189ClonePlayer);
    copyLocation_ = Method(env, other, notch189CopyLocation);
    entityId_ = Method(env, other, notch189EntityId);
    findEntity_ = Method(env, world, notch189FindEntity);
    addEntity_ = Method(env, world, notch189AddEntity);
    removeEntity_ = Method(env, world, notch189RemoveEntity);
    setLocation_ = Method(env, player, notch189SetLocation);
    y_ = Field(env, player, notch189.y);
    noClip_ = Field(env, player, notch189NoClip);
    inWater_ = Field(env, player, notch189InWater);
    factor_ = Field(env, player, notch189MovementFactor);
    capabilities_ = Field(env, player, notch189PlayerCapabilities);
    allowFlying_ = Field(env, capabilities, notch189AllowFlying);
    jump_ = Field(env, options, notch189JumpKey);
    sneak_ = Field(env, options, notch189SneakKey);
    for (std::size_t axis = 0; axis < motion_.size(); ++axis) {
        motion_[axis] = Field(env, player, notch189Motion[axis]);
    }
    if (!otherPlayerConstructor_ || !profile_ || !clonePlayer_ || !copyLocation_ || !entityId_ ||
        !findEntity_ || !addEntity_ || !removeEntity_ || !setLocation_ || !y_ || !noClip_ || !inWater_ ||
        !factor_ || !capabilities_ || !allowFlying_ || !jump_ || !sneak_ ||
        !motion_[0] || !motion_[1] || !motion_[2]) return false;
    otherPlayer_ = static_cast<jclass>(env->NewGlobalRef(other));
    return CheckJni(env) && otherPlayer_;
}

bool TickModules::SetFreecam(JNIEnv* env, bool enabled) noexcept {
    if (!enabled) return StopFreecam(env);
    if (cameraPlayer_) return true;
    const LocalFrame frame(env);
    if (!CheckJni(env) || !frame) return false;
    const jobject game = env->CallStaticObjectMethod(minecraft_, instance_);
    if (!CheckJni(env) || !game) return false;
    const jobject player = env->GetObjectField(game, player_);
    const jobject world = env->GetObjectField(game, world_);
    if (!CheckJni(env) || !player || !world) return false;
    const jobject profile = env->CallObjectMethod(player, profile_);
    if (!CheckJni(env) || !profile) return false;
    const jobject body = env->NewObject(otherPlayer_, otherPlayerConstructor_, world, profile);
    if (!CheckJni(env) || !body) return false;
    env->CallVoidMethod(body, clonePlayer_, player, JNI_TRUE);
    if (!CheckJni(env)) return false;
    env->CallVoidMethod(body, copyLocation_, player);
    if (!CheckJni(env)) return false;
    env->SetFloatField(body, headYaw_, env->GetFloatField(player, headYaw_));
    const jobject collision = env->CallObjectMethod(world, findEntity_, -2);
    if (!CheckJni(env)) return false;
    bodyId_ = collision ? env->CallIntMethod(body, entityId_) : -2;
    if (!CheckJni(env)) return false;
    const jobject caps = env->GetObjectField(player, capabilities_);
    if (!CheckJni(env) || !caps) return false;

    cameraX_ = env->GetDoubleField(player, x_);
    cameraY_ = env->GetDoubleField(player, y_);
    cameraZ_ = env->GetDoubleField(player, z_);
    cameraFactor_ = env->GetFloatField(player, factor_);
    cameraNoClip_ = env->GetBooleanField(player, noClip_);
    cameraFlying_ = env->GetBooleanField(caps, allowFlying_);
    if (!CheckJni(env)) return false;

    jobject references[3]{};
    const jobject locals[]{player, world, body};
    for (std::size_t index = 0; index < 3; ++index) {
        references[index] = env->NewGlobalRef(locals[index]);
        if (!CheckJni(env) || !references[index]) {
            for (const jobject reference : references) if (reference) env->DeleteGlobalRef(reference);
            return false;
        }
    }
    cameraPlayer_ = references[0];
    cameraWorld_ = references[1];
    cameraBody_ = references[2];
    env->CallVoidMethod(world, addEntity_, bodyId_, body);
    if (!CheckJni(env)) {
        StopFreecam(env);
        return false;
    }
    settings.freecam = true;
    return true;
}

bool TickModules::StopFreecam(JNIEnv* env) noexcept {
    settings.freecam = false;
    if (!cameraPlayer_) return true;
    const LocalFrame frame(env);
    if (!CheckJni(env) || !frame) return false;
    const jobject caps = env->GetObjectField(cameraPlayer_, capabilities_);
    if (!CheckJni(env) || !caps) return false;
    env->SetBooleanField(cameraPlayer_, noClip_, cameraNoClip_);
    env->SetBooleanField(caps, allowFlying_, cameraFlying_);
    env->SetFloatField(cameraPlayer_, factor_, cameraFactor_);
    const float yaw = env->GetFloatField(cameraPlayer_, yaw_);
    const float pitch = env->GetFloatField(cameraPlayer_, pitch_);
    if (!CheckJni(env)) return false;
    env->CallVoidMethod(cameraPlayer_, setLocation_, cameraX_, cameraY_, cameraZ_, yaw, pitch);
    if (!CheckJni(env)) return false;
    const jobject body = env->CallObjectMethod(cameraWorld_, findEntity_, bodyId_);
    if (!CheckJni(env)) return false;
    if (body && env->IsSameObject(body, cameraBody_)) {
        env->CallObjectMethod(cameraWorld_, removeEntity_, bodyId_);
        if (!CheckJni(env)) return false;
    }
    env->DeleteGlobalRef(cameraBody_);
    env->DeleteGlobalRef(cameraWorld_);
    env->DeleteGlobalRef(cameraPlayer_);
    cameraBody_ = cameraWorld_ = cameraPlayer_ = nullptr;
    return true;
}

void TickModules::Fly(JNIEnv* env, jobject options) noexcept {
    const bool up = KeyDown(env, options, jump_);
    const bool down = KeyDown(env, options, sneak_);
    env->SetBooleanField(cameraPlayer_, noClip_, JNI_TRUE);
    env->SetBooleanField(cameraPlayer_, onGround_, JNI_FALSE);
    env->SetBooleanField(cameraPlayer_, inWater_, JNI_FALSE);
    env->SetDoubleField(cameraPlayer_, motion_[0], 0);
    env->SetDoubleField(cameraPlayer_, motion_[1], (static_cast<int>(up) - static_cast<int>(down)) * 0.65);
    env->SetDoubleField(cameraPlayer_, motion_[2], 0);
    env->SetFloatField(cameraPlayer_, factor_, 1.0F);
}

bool TickModules::InitializePackets(JNIEnv* env, jclass player) noexcept {
    const LocalFrame frame(env);
    if (!CheckJni(env) || !frame) return false;
    const auto find = [env](const char* name) {
        const jclass type = env->FindClass(name);
        return CheckJni(env) ? type : nullptr;
    };
    const jclass position = find(notch189PositionPacket);
    const jclass positionLook = find(notch189PositionLookPacket);
    const jclass useAction = find(notch189UseEntityAction);
    const jclass bounds = find("aug");
    if (!position || !positionLook || !useAction || !bounds) return false;
    for (std::size_t index = 0; index < freecamBlocked_.size(); ++index) {
        const jclass type = find(notch189FreecamBlockedPackets[index]);
        if (!type) return false;
        freecamBlocked_[index] = static_cast<jclass>(env->NewGlobalRef(type));
        if (!CheckJni(env) || !freecamBlocked_[index]) return false;
    }

    positionConstructor_ = Method(env, position, notch189PositionConstructor);
    positionLookConstructor_ = Method(env, positionLook, notch189PositionLookConstructor);
    const auto useEntity = find(notch189UseEntityPacket);
    if (!useEntity) return false;
    useAction_ = Method(env, useEntity, notch189GetUseAction);
    const auto attack = StaticField(env, useAction, notch189AttackAction);
    getBounds_ = Method(env, player, notch189Bounds);
    minY_ = Field(env, bounds, notch189MinY);
    swinging_ = Field(env, player, notch189Swinging);
    headYaw_ = Field(env, player, notch189HeadYaw);
    pitch_ = Field(env, player, notch189.pitch);
    onGround_ = Field(env, player, notch189.onGround);
    if (!positionConstructor_ || !positionLookConstructor_ || !useAction_ || !attack || !getBounds_ ||
        !minY_ || !swinging_ || !headYaw_ || !pitch_ || !onGround_) return false;

    const jobject action = env->GetStaticObjectField(useAction, attack);
    if (!CheckJni(env) || !action) return false;
    attackAction_ = env->NewGlobalRef(action);
    if (!CheckJni(env) || !attackAction_) return false;
    positionPacket_ = static_cast<jclass>(env->NewGlobalRef(position));
    if (!CheckJni(env) || !positionPacket_) return false;
    positionLookPacket_ = static_cast<jclass>(env->NewGlobalRef(positionLook));
    return CheckJni(env) && positionLookPacket_;
}

jobject TickModules::PositionPacket(JNIEnv* env, jobject player, bool look) const noexcept {
    const jobject bounds = env->CallObjectMethod(player, getBounds_);
    if (!CheckJni(env) || !bounds) return nullptr;
    double offset = 0;
    if (settings.positionOffset && env->GetBooleanField(player, swinging_)) {
        const float head = env->GetFloatField(player, headYaw_);
        offset = std::cos((head - 90.0) / degrees) * 0.5;
    }
    const double x = env->GetDoubleField(player, x_) + offset;
    const double y = env->GetDoubleField(bounds, minY_);
    const double z = env->GetDoubleField(player, z_) + offset;
    const jboolean onGround = env->GetBooleanField(player, onGround_);
    env->DeleteLocalRef(bounds);
    if (!CheckJni(env)) return nullptr;
    if (look) {
        const jfloat yaw = env->GetFloatField(player, yaw_);
        const jfloat pitch = env->GetFloatField(player, pitch_);
        return env->NewObject(positionLookPacket_, positionLookConstructor_, x, y, z, yaw, pitch, onGround);
    }
    return env->NewObject(positionPacket_, positionConstructor_, x, y, z, onGround);
}

void TickModules::Outgoing(JNIEnv* env, jobject manager, jobject packet) noexcept {
    if (settings.freecam && packet) {
        for (const jclass blocked : freecamBlocked_) {
            if (env->IsInstanceOf(packet, blocked)) return;
        }
    }
    const LocalFrame frame(env);
    if (!CheckJni(env) || !frame) {
        env->CallVoidMethod(manager, sendPacket_, packet);
        return;
    }
    const jobject game = env->CallStaticObjectMethod(minecraft_, instance_);
    if (!CheckJni(env) || !game) {
        env->CallVoidMethod(manager, sendPacket_, packet);
        return;
    }
    const jobject player = env->GetObjectField(game, player_);
    if (CheckJni(env) && player && packet) {
        if (settings.criticals && env->IsInstanceOf(packet, freecamBlocked_[1])) {
            const jobject action = env->CallObjectMethod(packet, useAction_);
            if (CheckJni(env) && env->IsSameObject(action, attackAction_)) {
                // The original queue hook rewrites all four requested positions to the player's current bounds.
                for (int move = 0; move < 4; ++move) {
                    const jobject position = PositionPacket(env, player, false);
                    if (!CheckJni(env) || !position) break;
                    env->CallVoidMethod(manager, sendPacket_, position);
                    if (env->ExceptionCheck()) return;
                    env->DeleteLocalRef(position);
                }
            }
        }
        if (settings.positionOffset) {
            const bool look = env->IsInstanceOf(packet, positionLookPacket_);
            if (look || env->IsInstanceOf(packet, positionPacket_)) {
                const jobject replacement = PositionPacket(env, player, look);
                if (CheckJni(env) && replacement) packet = replacement;
            }
        }
    }
    env->CallVoidMethod(manager, sendPacket_, packet);
}

bool TickModules::InitializeReleaseUse(JNIEnv* env, jclass player) noexcept {
    const LocalFrame frame(env);
    if (!CheckJni(env) || !frame) return false;
    const auto find = [env](const char* name) {
        const jclass type = env->FindClass(name);
        return CheckJni(env) ? type : nullptr;
    };
    const jclass packet = find(notch189DiggingPacket);
    const jclass action = find(notch189DiggingAction);
    const jclass position = find(notch189BlockPos);
    const jclass facing = find(notch189Facing);
    const jclass network = find(notch189NetworkManager);
    const jclass play = find(notch189PlayHandler);
    if (!packet || !action || !position || !facing || !network || !play) return false;
    const auto getConstant = [env](jclass type, MemberMapping member) {
        const jfieldID field = StaticField(env, type, member);
        if (!field) return static_cast<jobject>(nullptr);
        const jobject constant = env->GetStaticObjectField(type, field);
        if (!CheckJni(env) || !constant) return static_cast<jobject>(nullptr);
        const jobject global = env->NewGlobalRef(constant);
        return CheckJni(env) ? global : nullptr;
    };
    releaseAction_ = getConstant(action, notch189ReleaseItem);
    origin_ = getConstant(position, notch189Origin);
    down_ = getConstant(facing, notch189Down);
    handler_ = Field(env, player, notch189PlayerHandler);
    blocking_ = Method(env, player, notch189Blocking);
    getNetworkManager_ = Method(env, play, notch189GetNetworkManager);
    sendPacket_ = Method(env, network, notch189SendPacket);
    diggingConstructor_ = Method(env, packet, notch189DiggingConstructor);
    if (!releaseAction_ || !origin_ || !down_ || !handler_ || !blocking_ ||
        !getNetworkManager_ || !sendPacket_ || !diggingConstructor_) return false;
    diggingPacket_ = static_cast<jclass>(env->NewGlobalRef(packet));
    return CheckJni(env) && diggingPacket_;
}

void TickModules::ReleaseUseItem(JNIEnv* env, jobject player) const noexcept {
    const LocalFrame frame(env);
    if (!CheckJni(env) || !frame) return;
    const bool blocking = env->CallBooleanMethod(player, blocking_) == JNI_TRUE;
    if (!CheckJni(env) || !blocking) return;
    const jobject handler = env->GetObjectField(player, handler_);
    if (!CheckJni(env) || !handler) return;
    const jobject manager = env->CallObjectMethod(handler, getNetworkManager_);
    if (!CheckJni(env) || !manager) return;
    const jobject packet = env->NewObject(diggingPacket_, diggingConstructor_, releaseAction_, origin_, down_);
    if (!CheckJni(env) || !packet) return;
    env->CallVoidMethod(manager, sendPacket_, packet);
    CheckJni(env);
}

void TickModules::SetSensitivity(JNIEnv* env, jobject options, bool reduce) noexcept {
    if (!options) return;
    if (reduce) {
        if (!sensitivityReduced_) previousSensitivity_ = env->GetFloatField(options, sensitivity_);
        env->SetFloatField(options, sensitivity_, previousSensitivity_ * 0.5F);
    } else if (sensitivityReduced_) {
        env->SetFloatField(options, sensitivity_, previousSensitivity_);
    }
    sensitivityReduced_ = reduce;
}

void TickModules::SetHaste(JNIEnv* env, jobject player, bool apply) noexcept {
    if (hastePlayer_ && (!apply || !env->IsSameObject(hastePlayer_, player))) {
        env->CallVoidMethod(hastePlayer_, removeEffect_, hasteId);
        if (!CheckJni(env)) return;
        env->DeleteGlobalRef(hastePlayer_);
        hastePlayer_ = nullptr;
    }
    if (!apply) return;
    if (!hastePlayer_) {
        hastePlayer_ = env->NewGlobalRef(player);
        if (!CheckJni(env) || !hastePlayer_) return;
    }
    const jobject equipped = env->CallObjectMethod(player, equippedItem_);
    if (!CheckJni(env)) return;
    const jobject effect = env->NewObject(effect_, effectConstructor_, hasteId, 100, equipped ? 0 : 1);
    if (!CheckJni(env) || !effect) return;
    env->CallVoidMethod(player, addEffect_, effect);
    CheckJni(env);
}

bool TickModules::KeyDown(JNIEnv* env, jobject options, jfieldID binding) const noexcept {
    const jobject key = env->GetObjectField(options, binding);
    if (!CheckJni(env) || !key) return false;
    const bool down = env->CallBooleanMethod(key, isKeyDown_) == JNI_TRUE;
    return CheckJni(env) && down;
}

void TickModules::Attack(JNIEnv* env, jobject game) const noexcept {
    const jint previous = env->GetIntField(game, clickCounter_);
    env->SetIntField(game, clickCounter_, 0);
    env->CallVoidMethod(game, click_);
    CheckJni(env);
    if (!env->GetIntField(game, clickCounter_)) env->SetIntField(game, clickCounter_, previous);
}

void TickModules::Aim(JNIEnv* env, jobject world, jobject player) const noexcept {
    const jobject players = env->GetObjectField(world, playerEntities_);
    if (!CheckJni(env) || !players) return;
    const jint count = env->CallIntMethod(players, size_);
    if (!CheckJni(env) || count < 2) return;
    const jobject reference = env->CallObjectMethod(players, get_, 1);
    if (!CheckJni(env) || !reference) return;
    const jdouble x = env->GetDoubleField(player, x_);
    const jdouble z = env->GetDoubleField(player, z_);
    const jdouble referenceDistance = env->CallDoubleMethod(player, distanceSquared_, reference);
    if (!CheckJni(env)) return;
    for (jint index = 0; index < count; ++index) {
        const LocalFrame frame(env);
        if (!CheckJni(env) || !frame) return;
        const jobject other = env->CallObjectMethod(players, get_, index);
        if (!CheckJni(env)) return;
        if (!other || env->IsSameObject(player, other)) continue;
        const jdouble otherDistance = env->CallDoubleMethod(player, distanceSquared_, other);
        if (!CheckJni(env)) return;
        const jobject target = otherDistance < referenceDistance ? other : reference;
        const jfloat distance = env->CallFloatMethod(player, distance_, target);
        if (!CheckJni(env)) return;
        if (distance >= 6.0F) continue;

        const jfloat yaw = env->GetFloatField(player, yaw_);
        const jdouble targetX = env->GetDoubleField(target, x_);
        const jdouble targetZ = env->GetDoubleField(target, z_);
        const double difference = std::remainder(std::atan2(targetZ - z, targetX - x) * degrees - 90.0 - yaw, 360.0);
        const double angle = std::abs(difference);
        if (angle <= 10.0 || angle >= 50.0) continue;
        const bool visible = env->CallBooleanMethod(player, canSee_, target) == JNI_TRUE;
        if (!CheckJni(env)) return;
        const bool invisible = env->CallBooleanMethod(target, invisible_) == JNI_TRUE;
        if (!CheckJni(env)) return;
        if (visible && !invisible) {
            env->SetFloatField(player, yaw_, yaw + static_cast<jfloat>(
                std::copysign(settings.halfAimDegrees / 2.0, difference)));
        }
    }
}

void TickModules::ReadRadar(JNIEnv* env, jobject world, jobject player, RadarSnapshot& radar) const noexcept {
    const jobject players = env->GetObjectField(world, playerEntities_);
    if (!CheckJni(env) || !players) return;
    const jint count = env->CallIntMethod(players, size_);
    if (!CheckJni(env) || count < 2) return;
    jdouble closest = -1;
    const double x = env->GetDoubleField(player, x_);
    const double z = env->GetDoubleField(player, z_);
    const float yaw = env->GetFloatField(player, yaw_);
    for (jint index = 0; index < count; ++index) {
        const LocalFrame frame(env);
        if (!CheckJni(env) || !frame) return;
        const jobject other = env->CallObjectMethod(players, get_, index);
        if (!CheckJni(env)) return;
        if (!other || env->IsSameObject(player, other)) continue;
        const bool invisible = env->CallBooleanMethod(other, invisible_) == JNI_TRUE;
        if (!CheckJni(env)) return;
        if (invisible) continue;

        const jdouble squareDistance = env->CallDoubleMethod(player, distanceSquared_, other);
        if (!CheckJni(env)) return;
        radar.near10 += squareDistance <= 100.0;
        radar.near30 += squareDistance <= 900.0;
        radar.near50 += squareDistance <= 2500.0;
        if (closest >= 0.0 && squareDistance >= closest) continue;
        closest = squareDistance;
        const double targetX = env->GetDoubleField(other, x_);
        const double targetZ = env->GetDoubleField(other, z_);
        radar.angle = static_cast<int>(-std::remainder(std::atan2(targetZ - z, targetX - x) * degrees - 90.0 - yaw, 360.0));
        const auto text = static_cast<jstring>(env->CallObjectMethod(other, name_));
        if (!CheckJni(env) || !text) continue;
        const jsize length = std::min<jsize>(env->GetStringLength(text), 63);
        const jchar* const characters = env->GetStringChars(text, nullptr);
        if (!CheckJni(env) || !characters) continue;
        for (jsize character = 0; character < length; ++character) {
            radar.closest[character] = static_cast<wchar_t>(characters[character]);
        }
        radar.closest[length] = L'\0';
        env->ReleaseStringChars(text, characters);
    }
}

void TickModules::Run(JNIEnv* env, RadarSnapshot* radar) noexcept {
    const LocalFrame frame(env);
    if (!CheckJni(env) || !frame) return;
    const jobject game = env->CallStaticObjectMethod(minecraft_, instance_);
    if (!CheckJni(env) || !game) return;
    const jobject options = env->GetObjectField(game, options_);
    const jobject player = env->GetObjectField(game, player_);
    const jobject world = env->GetObjectField(game, world_);
    const bool inWorld = world && player;
    if (!CheckJni(env)) return;
    if (cameraPlayer_ && (!env->IsSameObject(cameraPlayer_, player) || !env->IsSameObject(cameraWorld_, world))) {
        if (!StopFreecam(env)) return;
    }
    if (!env->IsSameObject(player, currentPlayer_)) {
        if (currentPlayer_) env->DeleteGlobalRef(currentPlayer_);
        currentPlayer_ = player ? env->NewGlobalRef(player) : nullptr;
        if (!CheckJni(env)) return;
        sinceAttack_ = 0;
        SetSensitivity(env, options, false);
    }
    SetHaste(env, player, inWorld && settings.fastMine);
    if (!inWorld || !options) {
        SetSensitivity(env, options, false);
        return;
    }
    if (cameraPlayer_) Fly(env, options);
    if (radar) ReadRadar(env, world, player, *radar);
    const jobject hit = env->GetObjectField(game, mouseOver_);
    const jobject target = hit ? env->GetObjectField(hit, hitEntity_) : nullptr;
    const bool inGui = env->GetObjectField(game, currentScreen_) != nullptr;
    if (!CheckJni(env)) return;
    SetSensitivity(env, options, settings.sens && target);
    if (settings.sprint && KeyDown(env, options, forward_)) {
        env->CallVoidMethod(player, setSprint_, JNI_TRUE);
        CheckJni(env);
    }
    if (settings.breakDelay) {
        const jobject controller = env->GetObjectField(game, controller_);
        if (controller) env->SetIntField(controller, breakDelay_, 0);
    }

    sinceAttack_ = std::min(sinceAttack_ + 1, 4);
    if (inGui) return;
    if (settings.slowdown) ReleaseUseItem(env, player);
    if (settings.triggerbot && target && sinceAttack_ == 4 && env->GetIntField(target, age_) >= 20) {
        const bool alive = env->CallBooleanMethod(target, alive_) == JNI_TRUE;
        if (!CheckJni(env)) return;
        const bool invisible = env->CallBooleanMethod(target, invisible_) == JNI_TRUE;
        if (!CheckJni(env)) return;
        const bool usingItem = env->CallBooleanMethod(player, usingItem_) == JNI_TRUE;
        if (!CheckJni(env)) return;
        if (alive && !invisible && !usingItem) {
            Attack(env, game);
            sinceAttack_ = 0;
        }
    }
    const bool attacking = (settings.aimbot || settings.autoClicker) && KeyDown(env, options, attack_);
    if (settings.autoClicker && attacking) {
        const auto now = std::chrono::steady_clock::now();
        if (now >= nextClick_) {
            Attack(env, game);
            std::uniform_real_distribution<double> jitter(0.0, 1.0);
            const double rate = settings.halfClicksPerSecond / 2.0 - jitter(random_) + jitter(random_) + jitter(random_);
            nextClick_ = now + std::chrono::milliseconds(static_cast<int>(1000.0 / rate));
        }
    }
    if (settings.aimbot && attacking && !target) Aim(env, world, player);
}

bool TickModules::Reset(JNIEnv* env) noexcept {
    if (sensitivityReduced_) {
        const jobject game = env->CallStaticObjectMethod(minecraft_, instance_);
        if (!CheckJni(env) || !game) return false;
        const jobject options = env->GetObjectField(game, options_);
        SetSensitivity(env, options, false);
        if (options) env->DeleteLocalRef(options);
        env->DeleteLocalRef(game);
    }
    SetHaste(env, nullptr, false);
    const bool cameraRestored = StopFreecam(env);
    return SetXray(env, false) && cameraRestored && !sensitivityReduced_ && !hastePlayer_;
}

bool TickModules::SetXray(JNIEnv* env, bool enabled) noexcept {
    if (fullBright_ == enabled) return true;
    const LocalFrame frame(env);
    if (!CheckJni(env) || !frame) return false;
    const jobject game = env->CallStaticObjectMethod(minecraft_, instance_);
    if (!CheckJni(env) || !game) return false;
    const jobject options = env->GetObjectField(game, options_);
    if (!CheckJni(env) || !options) return false;
    if (enabled) previousGamma_ = env->GetFloatField(options, gamma_);
    env->SetFloatField(options, gamma_, enabled ? 1000.0F : previousGamma_);
    if (!CheckJni(env)) return false;
    fullBright_ = enabled;
    const jobject world = env->GetObjectField(game, world_);
    const jobject renderer = env->GetObjectField(game, renderGlobal_);
    if (!CheckJni(env)) return false;
    if (world && renderer) {
        env->CallVoidMethod(renderer, reloadChunks_);
        return CheckJni(env);
    }
    return true;
}

void TickModules::Release(JNIEnv* env) noexcept {
    if (currentPlayer_) env->DeleteGlobalRef(currentPlayer_);
    if (hastePlayer_) env->DeleteGlobalRef(hastePlayer_);
    if (minecraft_) env->DeleteGlobalRef(minecraft_);
    if (effect_) env->DeleteGlobalRef(effect_);
    if (diggingPacket_) env->DeleteGlobalRef(diggingPacket_);
    if (releaseAction_) env->DeleteGlobalRef(releaseAction_);
    if (origin_) env->DeleteGlobalRef(origin_);
    if (down_) env->DeleteGlobalRef(down_);
    if (attackAction_) env->DeleteGlobalRef(attackAction_);
    if (positionPacket_) env->DeleteGlobalRef(positionPacket_);
    if (positionLookPacket_) env->DeleteGlobalRef(positionLookPacket_);
    if (otherPlayer_) env->DeleteGlobalRef(otherPlayer_);
    for (const jclass blocked : freecamBlocked_) {
        if (blocked) env->DeleteGlobalRef(blocked);
    }
    *this = {};
}

} // namespace minecraft_native
