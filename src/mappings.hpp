#pragma once

namespace minecraft_native {

struct MemberMapping {
    const char* name;
    const char* signature;
};

struct GameMappings {
    const char* minecraftClass;
    const char* localPlayerClass;
    MemberMapping minecraftInstance;
    MemberMapping localPlayer;
    MemberMapping world;
    MemberMapping gameHasFocus;
    MemberMapping currentScreen;
    MemberMapping runTick;
    MemberMapping x, y, z, yaw, pitch, onGround;
};

// Vanilla 1.8.9 client JAR. EntityPlayerSP inherits these fields from Entity.
inline constexpr GameMappings notch189{
    "ave", "bew", {"A", "()Lave;"}, {"h", "Lbew;"}, {"f", "Lbdb;"}, {"w", "Z"}, {"m", "Laxu;"},
    {"s", "()V"},
    {"s", "D"}, {"t", "D"}, {"u", "D"}, {"y", "F"}, {"z", "F"}, {"C", "Z"},
};

struct PauseMappings {
    const char* screenClass;
    const char* pauseClass;
    const char* buttonClass;
    MemberMapping width, height, buttons;
    MemberMapping buttonConstructor, buttonX, buttonY;
};

inline constexpr PauseMappings notch189Pause{
    "axu", "axp", "avs", {"l", "I"}, {"m", "I"}, {"n", "Ljava/util/List;"},
    {"<init>", "(IIIIILjava/lang/String;)V"}, {"h", "I"}, {"i", "I"},
};
inline constexpr const char* notch189Stats = "ayf";

inline constexpr const char* notch189PlayerBase = "wn";
inline constexpr MemberMapping notch189Attack{"f", "(Lpk;)V"};
inline constexpr MemberMapping notch189InsideOpaque{"aj", "()Z"};
inline constexpr MemberMapping notch189Sleeping{"bw", "Z"};
inline constexpr MemberMapping notch189PlayerUpdate{"t_", "()V"};
inline constexpr MemberMapping notch189IsSpectator{"v", "()Z"};
inline constexpr const char* notch189Renderer = "bfk";
inline constexpr MemberMapping notch189Pick{"a", "(F)V"};
inline constexpr const char* notch189PlayHandler = "bcy";
inline constexpr MemberMapping notch189Velocity{"a", "(Lhm;)V"};
inline constexpr MemberMapping notch189LivingUpdate{"m", "()V"};
inline constexpr const char* notch189ItemRenderer = "bfn";
inline constexpr MemberMapping notch189RenderItem{"a", "(F)V"};
inline constexpr MemberMapping notch189TransformItem{"b", "(FF)V"};
inline constexpr MemberMapping notch189TransformBlock{"d", "()V"};
inline constexpr const char* notch189BlockDispatcher = "bgd";
inline constexpr MemberMapping notch189RenderBlock{"a", "(Lalz;Lcj;Ladq;Lbfd;)Z"};
inline constexpr const char* notch189Blocks = "afi";
inline constexpr MemberMapping notch189XrayBlocks[]{
    {"q", "Lafh;"}, {"ae", "Lafs;"}, {"p", "Lafh;"}, {"o", "Lafh;"}, {"ac", "Lafh;"},
    {"ag", "Lafh;"}, {"aC", "Lafh;"}, {"bP", "Lafh;"}, {"cA", "Lafh;"}, {"co", "Lafh;"}, {"x", "Lafh;"},
};
inline constexpr MemberMapping notch189Gamma{"aJ", "F"};
inline constexpr const char* notch189RenderGlobalClass = "bfr";
inline constexpr MemberMapping notch189RenderGlobal{"g", "Lbfr;"};
inline constexpr MemberMapping notch189ReloadChunks{"a", "()V"};
inline constexpr const char* notch189DiggingPacket = "ir";
inline constexpr const char* notch189DiggingAction = "ir$a";
inline constexpr const char* notch189BlockPos = "cj";
inline constexpr const char* notch189Facing = "cq";
inline constexpr const char* notch189NetworkManager = "ek";
inline constexpr MemberMapping notch189PlayerHandler{"a", "Lbcy;"};
inline constexpr MemberMapping notch189Blocking{"bW", "()Z"};
inline constexpr MemberMapping notch189GetNetworkManager{"a", "()Lek;"};
inline constexpr MemberMapping notch189SendPacket{"a", "(Lff;)V"};
inline constexpr MemberMapping notch189ReleaseItem{"f", "Lir$a;"};
inline constexpr MemberMapping notch189Origin{"a", "Lcj;"};
inline constexpr MemberMapping notch189Down{"a", "Lcq;"};
inline constexpr MemberMapping notch189DiggingConstructor{"<init>", "(Lir$a;Lcj;Lcq;)V"};
inline constexpr MemberMapping notch189QueuePacket{"a", "(Lff;)V"};
inline constexpr const char* notch189MovementPacket = "ip";
inline constexpr const char* notch189PositionPacket = "ip$a";
inline constexpr const char* notch189PositionLookPacket = "ip$b";
inline constexpr const char* notch189UseEntityPacket = "in";
inline constexpr const char* notch189UseEntityAction = "in$a";
inline constexpr const char* notch189FreecamBlockedPackets[]{"ip", "in", "is", "iy", "ja"};
inline constexpr MemberMapping notch189PositionConstructor{"<init>", "(DDDZ)V"};
inline constexpr MemberMapping notch189PositionLookConstructor{"<init>", "(DDDFFZ)V"};
inline constexpr MemberMapping notch189AttackAction{"b", "Lin$a;"};
inline constexpr MemberMapping notch189GetUseAction{"a", "()Lin$a;"};
inline constexpr MemberMapping notch189Swinging{"ar", "Z"};
inline constexpr MemberMapping notch189HeadYaw{"aK", "F"};
inline constexpr MemberMapping notch189Bounds{"aR", "()Laug;"};
inline constexpr MemberMapping notch189MinY{"b", "D"};
inline constexpr const char* notch189OtherPlayer = "bex";
inline constexpr const char* notch189WorldClient = "bdb";
inline constexpr const char* notch189Capabilities = "wl";
inline constexpr MemberMapping notch189OtherPlayerConstructor{"<init>", "(Ladm;Lcom/mojang/authlib/GameProfile;)V"};
inline constexpr MemberMapping notch189Profile{"cd", "()Lcom/mojang/authlib/GameProfile;"};
inline constexpr MemberMapping notch189ClonePlayer{"a", "(Lwn;Z)V"};
inline constexpr MemberMapping notch189CopyLocation{"m", "(Lpk;)V"};
inline constexpr MemberMapping notch189EntityId{"F", "()I"};
inline constexpr MemberMapping notch189FindEntity{"a", "(I)Lpk;"};
inline constexpr MemberMapping notch189AddEntity{"a", "(ILpk;)V"};
inline constexpr MemberMapping notch189RemoveEntity{"e", "(I)Lpk;"};
inline constexpr MemberMapping notch189SetLocation{"a", "(DDDFF)V"};
inline constexpr MemberMapping notch189NoClip{"T", "Z"};
inline constexpr MemberMapping notch189InWater{"Y", "Z"};
inline constexpr MemberMapping notch189Motion[]{
    {"v", "D"}, {"w", "D"}, {"x", "D"},
};
inline constexpr MemberMapping notch189MovementFactor{"aM", "F"};
inline constexpr MemberMapping notch189PlayerCapabilities{"bA", "Lwl;"};
inline constexpr MemberMapping notch189AllowFlying{"c", "Z"};
inline constexpr MemberMapping notch189JumpKey{"ac", "Lavb;"};
inline constexpr MemberMapping notch189SneakKey{"ad", "Lavb;"};

struct TickMappings {
    const char* settingsClass;
    const char* keyClass;
    const char* controllerClass;
    const char* hitClass;
    const char* effectClass;
    MemberMapping settings, controller, mouseOver;
    MemberMapping forward, attack, sensitivity;
    MemberMapping isKeyDown, setSprint, breakDelay, hitEntity;
    MemberMapping effectConstructor, addEffect, removeEffect, equippedItem;
    MemberMapping alive, invisible, age, usingItem, click, clickCounter;
    const char* worldClass;
    MemberMapping playerEntities, distanceSquared, distance, canSee;
};

inline constexpr TickMappings notch189Tick{
    "avh", "avb", "bda", "auh", "pf",
    {"t", "Lavh;"}, {"c", "Lbda;"}, {"s", "Lauh;"},
    {"Y", "Lavb;"}, {"ai", "Lavb;"}, {"a", "F"},
    {"d", "()Z"}, {"d", "(Z)V"}, {"g", "I"}, {"d", "Lpk;"},
    {"<init>", "(III)V"}, {"c", "(Lpf;)V"}, {"l", "(I)V"}, {"bA", "()Lzx;"},
    {"ai", "()Z"}, {"ax", "()Z"}, {"W", "I"}, {"bS", "()Z"}, {"aw", "()V"}, {"ag", "I"},
    "adm", {"j", "Ljava/util/List;"}, {"h", "(Lpk;)D"}, {"g", "(Lpk;)F"}, {"t", "(Lpk;)Z"},
};

} // namespace minecraft_native
