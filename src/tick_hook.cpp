#include "tick_hook.hpp"
#include "diagnostics.hpp"
#include "jni_helpers.hpp"
#include "owner_callback.hpp"

#include <algorithm>
#include <cstring>
#include <iterator>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace minecraft_native {
namespace {

constexpr std::string_view bridgeName = "minecraft_native/TickBridge9";
constexpr std::string_view tickDescriptor = "(Lnt;Ljava/lang/String;)V";
constexpr std::string_view sprintDescriptor = "(Lwn;Z)V";
constexpr std::string_view velocityDescriptor = "(Lpk;DDD)V";
constexpr char blockHitDescriptor[] = "(Lbfn;FF)V";
constexpr auto modelDescriptor = "(Lbgf;Ladq;Lboq;Lalz;Lcj;Lbfd;)Z";
constexpr auto liquidDescriptor = "(Lbge;Ladq;Lalz;Lcj;Lbfd;)Z";
constexpr char packetDescriptor[] = "(Lek;Lff;)V";
struct HookTarget {
    const char* className;
    MemberMapping method;
    std::string_view bridgeMethod;
    std::string_view bridgeSignature;
};
constexpr HookTarget targets[] = {
    {notch189.minecraftClass, notch189.runTick, "forward", tickDescriptor},
    {notch189PlayerBase, notch189Attack, "setSprintAfterAttack", sprintDescriptor},
    {notch189Renderer, notch189Pick, "reachLimit", "()D"},
    {notch189PlayHandler, notch189Velocity, "applyVelocity", velocityDescriptor},
    {notch189.localPlayerClass, notch189LivingUpdate, "itemSlowdown", "()F"},
    {notch189ItemRenderer, notch189RenderItem, "blockHit", blockHitDescriptor},
    {notch189BlockDispatcher, notch189RenderBlock, "renderModel", modelDescriptor},
};
constexpr HookTarget outgoing{notch189PlayHandler, notch189QueuePacket, "sendQueuedPacket", packetDescriptor};
constexpr HookTarget opaque{notch189PlayerBase, notch189InsideOpaque, "skipOpaqueCheck", "(Lwn;)Z"};
constexpr HookTarget noClip{notch189PlayerBase, notch189PlayerUpdate, "canNoClip", "(Lwn;)Z"};
constexpr HookTarget followups[]{outgoing, opaque, noClip};
TickHook::Handler tickHandler = nullptr;
TickHook::PacketHandler outgoingHandler = nullptr;
jmethodID itemTransform = nullptr;
jmethodID blockTransform = nullptr;
bool blockHitEnabled = false;
bool reportedBlockHit = false;

using Bytes = std::vector<unsigned char>;

void U1(Bytes& bytes, unsigned int value) { bytes.push_back(static_cast<unsigned char>(value)); }
void U2(Bytes& bytes, unsigned int value) {
    U1(bytes, value >> 8);
    U1(bytes, value);
}
void U4(Bytes& bytes, unsigned int value) {
    U2(bytes, value >> 16);
    U2(bytes, value);
}
void Utf(Bytes& bytes, std::string_view text) {
    U1(bytes, 1);
    U2(bytes, static_cast<unsigned int>(text.size()));
    bytes.insert(bytes.end(), text.begin(), text.end());
}
void Pair(Bytes& bytes, unsigned int tag, unsigned int first, unsigned int second) {
    U1(bytes, tag);
    U2(bytes, first);
    U2(bytes, second);
}
void Class(Bytes& bytes, unsigned int name) {
    U1(bytes, 7);
    U2(bytes, name);
}

void StaticField(Bytes& bytes, unsigned int name, unsigned int signature) {
    U2(bytes, 0x0049); // public static volatile
    U2(bytes, name);
    U2(bytes, signature);
    U2(bytes, 0);
}

template <std::size_t Length>
void StaticMethodCode(Bytes& bytes, unsigned int name, unsigned int signature,
                      unsigned int stack, unsigned int locals, const unsigned char (&code)[Length]) {
    U2(bytes, 0x0009); // public static
    U2(bytes, name);
    U2(bytes, signature);
    U2(bytes, 1);
    U2(bytes, 15); // Code
    U4(bytes, 12 + Length);
    U2(bytes, stack);
    U2(bytes, locals);
    U4(bytes, Length);
    bytes.insert(bytes.end(), std::begin(code), std::end(code));
    U2(bytes, 0); // exception table
    U2(bytes, 0); // Code attributes
}

Bytes MakeBridge() {
    // Java 5 class file: call the vanilla profiler and invoke the native tick only while armed.
    Bytes bytes;
    U4(bytes, 0xCAFEBABE);
    U2(bytes, 0);
    U2(bytes, 49);
    U2(bytes, 132);
    Utf(bytes, bridgeName);                              // 1
    Class(bytes, 1);                                     // 2
    Utf(bytes, "java/lang/Object");                      // 3
    Class(bytes, 3);                                     // 4
    Utf(bytes, "enabled");                               // 5
    Utf(bytes, "Z");                                     // 6
    Pair(bytes, 12, 5, 6);                               // 7: enabled:Z
    Pair(bytes, 9, 2, 7);                                // 8: bridge.enabled
    Utf(bytes, "tick");                                  // 9
    Utf(bytes, "()V");                                   // 10
    Pair(bytes, 12, 9, 10);                              // 11: tick()V
    Pair(bytes, 10, 2, 11);                              // 12: bridge.tick
    Utf(bytes, "forward");                               // 13
    Utf(bytes, tickDescriptor);                          // 14
    Utf(bytes, "Code");                                  // 15
    Utf(bytes, "nt");                                    // 16
    Class(bytes, 16);                                    // 17
    Utf(bytes, "a");                                     // 18
    Utf(bytes, "(Ljava/lang/String;)V");                 // 19
    Pair(bytes, 12, 18, 19);                             // 20: a(String)V
    Pair(bytes, 10, 17, 20);                             // 21: nt.a
    Utf(bytes, "wn");                                    // 22
    Class(bytes, 22);                                    // 23
    Utf(bytes, "d");                                     // 24
    Utf(bytes, "(Z)V");                                  // 25
    Pair(bytes, 12, 24, 25);                             // 26: d(Z)V
    Pair(bytes, 10, 23, 26);                             // 27: wn.d
    Utf(bytes, "keepSprint");                            // 28
    Pair(bytes, 12, 28, 6);                              // 29: keepSprint:Z
    Pair(bytes, 9, 2, 29);                               // 30: bridge.keepSprint
    Utf(bytes, "setSprintAfterAttack");                   // 31
    Utf(bytes, sprintDescriptor);                        // 32
    Utf(bytes, "bew");                                   // 33
    Class(bytes, 33);                                    // 34
    Utf(bytes, "reach");                                 // 35
    Utf(bytes, "D");                                     // 36
    Pair(bytes, 12, 35, 36);                             // 37
    Pair(bytes, 9, 2, 37);                               // 38: bridge.reach
    Utf(bytes, "reachLimit");                            // 39
    Utf(bytes, "()D");                                   // 40
    Utf(bytes, "velocityScale");                         // 41
    Pair(bytes, 12, 41, 36);                             // 42
    Pair(bytes, 9, 2, 42);                               // 43: bridge.velocityScale
    Utf(bytes, "applyVelocity");                         // 44
    Utf(bytes, velocityDescriptor);                      // 45
    Utf(bytes, "pk");                                    // 46
    Class(bytes, 46);                                    // 47
    Utf(bytes, "i");                                     // 48
    Utf(bytes, "(DDD)V");                                // 49
    Pair(bytes, 12, 48, 49);                             // 50
    Pair(bytes, 10, 47, 50);                             // 51: pk.i
    Utf(bytes, "slowdown");                              // 52
    Utf(bytes, "F");                                     // 53
    Pair(bytes, 12, 52, 53);                             // 54
    Pair(bytes, 9, 2, 54);                               // 55: bridge.slowdown
    Utf(bytes, "itemSlowdown");                          // 56
    Utf(bytes, "()F");                                   // 57
    Utf(bytes, "blockHit");                              // 58
    Utf(bytes, blockHitDescriptor);                      // 59
    Utf(bytes, "visibleBlocks");                         // 60
    Utf(bytes, "Ljava/util/Set;");                        // 61
    Pair(bytes, 12, 60, 61);                             // 62
    Pair(bytes, 9, 2, 62);                               // 63
    Utf(bytes, "renderModel");                           // 64
    Utf(bytes, modelDescriptor);                         // 65
    Utf(bytes, "alz");                                   // 66
    Class(bytes, 66);                                    // 67
    Utf(bytes, "c");                                     // 68
    Utf(bytes, "()Lafh;");                               // 69
    Pair(bytes, 12, 68, 69);                             // 70
    Pair(bytes, 11, 67, 70);                             // 71: alz.c
    Utf(bytes, "java/util/Set");                          // 72
    Class(bytes, 72);                                    // 73
    Utf(bytes, "contains");                              // 74
    Utf(bytes, "(Ljava/lang/Object;)Z");                 // 75
    Pair(bytes, 12, 74, 75);                             // 76
    Pair(bytes, 11, 73, 76);                             // 77: Set.contains
    Utf(bytes, "afh");                                   // 78
    Class(bytes, 78);                                    // 79
    Utf(bytes, "(Ladq;Lcj;)V");                          // 80
    Pair(bytes, 12, 18, 80);                             // 81
    Pair(bytes, 10, 79, 81);                             // 82: afh.a
    Utf(bytes, "bgf");                                   // 83
    Class(bytes, 83);                                    // 84
    Utf(bytes, "(Ladq;Lboq;Lalz;Lcj;Lbfd;Z)Z");           // 85
    Pair(bytes, 12, 18, 85);                             // 86
    Pair(bytes, 10, 84, 86);                             // 87: bgf.a with face culling flag
    Utf(bytes, "(Ladq;Lboq;Lalz;Lcj;Lbfd;)Z");            // 88
    Pair(bytes, 12, 18, 88);                             // 89
    Pair(bytes, 10, 84, 89);                             // 90: vanilla bgf.a
    Utf(bytes, "renderLiquid");                          // 91
    Utf(bytes, liquidDescriptor);                        // 92
    Utf(bytes, "bge");                                   // 93
    Class(bytes, 93);                                    // 94
    Utf(bytes, "(Ladq;Lalz;Lcj;Lbfd;)Z");                 // 95
    Pair(bytes, 12, 18, 95);                             // 96
    Pair(bytes, 10, 94, 96);                             // 97: bge.a
    Utf(bytes, "packetOwner");                           // 98
    Utf(bytes, "Ljava/lang/Thread;");                     // 99
    Pair(bytes, 12, 98, 99);                             // 100
    Pair(bytes, 9, 2, 100);                              // 101
    Utf(bytes, "java/lang/Thread");                       // 102
    Class(bytes, 102);                                   // 103
    Utf(bytes, "currentThread");                         // 104
    Utf(bytes, "()Ljava/lang/Thread;");                   // 105
    Pair(bytes, 12, 104, 105);                           // 106
    Pair(bytes, 10, 103, 106);                           // 107
    Utf(bytes, "sendQueuedPacket");                      // 108
    Utf(bytes, packetDescriptor);                        // 109
    Utf(bytes, "outgoingPacket");                        // 110
    Pair(bytes, 12, 110, 109);                           // 111
    Pair(bytes, 10, 2, 111);                             // 112
    Utf(bytes, "ek");                                    // 113
    Class(bytes, 113);                                   // 114
    Utf(bytes, "(Lff;)V");                               // 115
    Pair(bytes, 12, 18, 115);                            // 116
    Pair(bytes, 10, 114, 116);                           // 117: ek.a
    Utf(bytes, "freecamPlayer");                          // 118
    Utf(bytes, "Lwn;");                                  // 119
    Pair(bytes, 12, 118, 119);                           // 120
    Pair(bytes, 9, 2, 120);                              // 121: bridge.freecamPlayer
    Utf(bytes, "skipOpaqueCheck");                       // 122
    Utf(bytes, opaque.bridgeSignature);                  // 123
    Utf(bytes, "bJ");                                    // 124: isPlayerSleeping
    Utf(bytes, "()Z");                                   // 125
    Pair(bytes, 12, 124, 125);                           // 126
    Pair(bytes, 10, 23, 126);                            // 127: wn.bJ
    Utf(bytes, "canNoClip");                             // 128
    Utf(bytes, notch189IsSpectator.name);                // 129
    Pair(bytes, 12, 129, 125);                           // 130
    Pair(bytes, 10, 23, 130);                            // 131: wn.v
    U2(bytes, 0x0031); // public final super
    U2(bytes, 2);
    U2(bytes, 4);
    U2(bytes, 0); // interfaces
    U2(bytes, 8); // fields
    StaticField(bytes, 5, 6);
    StaticField(bytes, 28, 6);
    StaticField(bytes, 35, 36);
    StaticField(bytes, 41, 36);
    StaticField(bytes, 52, 53);
    StaticField(bytes, 60, 61);
    StaticField(bytes, 98, 99);
    StaticField(bytes, 118, 119);
    U2(bytes, 13); // methods
    U2(bytes, 0x010A); // private static native tick()
    U2(bytes, 9);
    U2(bytes, 10);
    U2(bytes, 0);
    U2(bytes, 0x0109); // public static native blockHit
    U2(bytes, 58);
    U2(bytes, 59);
    U2(bytes, 0);
    U2(bytes, 0x010A); // private static native outgoingPacket
    U2(bytes, 110);
    U2(bytes, 109);
    U2(bytes, 0);
    const unsigned char code[] = {
        0xB2, 0, 8,          // getstatic enabled
        0x99, 0, 6,          // ifeq vanilla
        0xB8, 0, 12,         // invokestatic tick
        0x2A, 0x2B,          // vanilla: aload_0, aload_1
        0xB6, 0, 21,         // invokevirtual nt.a
        0xB1,                // return
    };
    StaticMethodCode(bytes, 13, 14, 2, 2, code);
    const unsigned char sprintCode[] = {
        0xB2, 0, 30,         // getstatic keepSprint
        0x99, 0, 11,         // ifeq vanilla
        0x2A,                // aload_0
        0xC1, 0, 34,         // instanceof bew
        0x99, 0, 4,          // ifeq vanilla
        0xB1,                // return
        0x2A, 0x1B,          // vanilla: aload_0, iload_1
        0xB6, 0, 27,         // invokevirtual wn.d
        0xB1,
    };
    StaticMethodCode(bytes, 31, 32, 2, 2, sprintCode);
    const unsigned char reachCode[]{0xB2, 0, 38, 0xAF}; // getstatic reach; dreturn
    StaticMethodCode(bytes, 39, 40, 2, 0, reachCode);
    const unsigned char velocityCode[]{
        0x2A, 0xC1, 0, 23,           // aload_0; instanceof wn
        0x99, 0, 24,                // ifeq vanilla
        0x2A,
        0x27, 0xB2, 0, 43, 0x6B,    // x * velocityScale
        0x29, 0xB2, 0, 43, 0x6B,    // y * velocityScale
        0x18, 5, 0xB2, 0, 43, 0x6B, // z * velocityScale
        0xB6, 0, 51, 0xB1,           // setVelocity; return
        0x2A, 0x27, 0x29, 0x18, 5,   // vanilla: entity, x, y, z
        0xB6, 0, 51, 0xB1,
    };
    StaticMethodCode(bytes, 44, 45, 9, 7, velocityCode);
    const unsigned char slowdownCode[]{0xB2, 0, 55, 0xAE};
    StaticMethodCode(bytes, 56, 57, 1, 0, slowdownCode);
    const unsigned char xrayModelCode[]{
        0xB2, 0, 63, 0x3A, 6, 0x19, 6, 0xC6, 0, 46, // Keep one Set snapshot; null -> vanilla.
        0x19, 6, 0x2D, 0xB9, 0, 71, 1, 0,          // state.getBlock()
        0xB9, 0, 77, 2, 0, 0x9A, 0, 5,             // Set.contains; allowed -> render
        0x03, 0xAC,                                // hidden: return false
        0x2D, 0xB9, 0, 71, 1, 0, 0x2B, 0x19, 4,
        0xB6, 0, 82,                               // Block.setBlockBoundsBasedOnState
        0x2A, 0x2B, 0x2C, 0x2D, 0x19, 4, 0x19, 5, 0x03,
        0xB6, 0, 87, 0xAC,                         // renderModel(..., false)
        0x2A, 0x2B, 0x2C, 0x2D, 0x19, 4, 0x19, 5,
        0xB6, 0, 90, 0xAC,                         // vanilla renderModel
    };
    StaticMethodCode(bytes, 64, 65, 7, 7, xrayModelCode);
    const unsigned char xrayLiquidCode[]{
        0xB2, 0, 63, 0xC6, 0, 5, 0x03, 0xAC,
        0x2A, 0x2B, 0x2C, 0x2D, 0x19, 4, 0xB6, 0, 97, 0xAC,
    };
    StaticMethodCode(bytes, 91, 92, 5, 5, xrayLiquidCode);
    const unsigned char packetCode[]{
        0xB2, 0, 101, 0xB8, 0, 107, 0xA6, 0, 9,  // Only dispatch natively on the armed game thread.
        0x2A, 0x2B, 0xB8, 0, 112, 0xB1,
        0x2A, 0x2B, 0xB6, 0, 117, 0xB1,           // vanilla
    };
    StaticMethodCode(bytes, 108, 109, 2, 2, packetCode);
    const unsigned char opaqueCode[]{
        0x2A, 0xB2, 0, 121, 0xA6, 0, 5, // Match only the local player currently in Freecam.
        0x04, 0xAC,                      // Skip the opaque block test.
        0x2A, 0xB6, 0, 127, 0xAC,        // Vanilla isPlayerSleeping() result.
    };
    StaticMethodCode(bytes, 122, 123, 2, 1, opaqueCode);
    const unsigned char noClipCode[]{
        0x2A, 0xB2, 0, 121, 0xA6, 0, 5,
        0x04, 0xAC,                      // Retain noclip for the active Freecam player.
        0x2A, 0xB6, 0, 131, 0xAC,        // Vanilla isSpectator() for everyone else.
    };
    StaticMethodCode(bytes, 128, 123, 2, 1, noClipCode);
    U2(bytes, 0); // class attributes
    return bytes;
}

class Reader {
public:
    explicit Reader(std::string_view bytes) : bytes_(bytes) {}
    unsigned int Byte() {
        return static_cast<unsigned char>(Take(1).front());
    }
    unsigned int Short() {
        const unsigned int high = Byte();
        return (high << 8) | Byte();
    }
    unsigned int Int() {
        const unsigned int high = Short();
        return (high << 16) | Short();
    }
    std::string_view Take(std::size_t count) {
        if (count > bytes_.size() - position_) throw std::out_of_range("class file truncated");
        const auto result = bytes_.substr(position_, count);
        position_ += count;
        return result;
    }
    std::size_t position() const { return position_; }

private:
    std::string_view bytes_;
    std::size_t position_ = 0;
};

struct Constant {
    unsigned int tag = 0;
    unsigned int first = 0;
    unsigned int second = 0;
    std::string_view text;
};

std::vector<Constant> ReadConstants(Reader& reader) {
    std::vector<Constant> pool(reader.Short());
    for (std::size_t index = 1; index < pool.size(); ++index) {
        auto& constant = pool[index];
        constant.tag = reader.Byte();
        switch (constant.tag) {
        case 1: constant.text = reader.Take(reader.Short()); break;
        case 3: case 4: constant.first = reader.Int(); break;
        case 5: case 6:
            constant.first = reader.Int();
            constant.second = reader.Int();
            ++index;
            break;
        case 7: case 8: case 16: case 19: case 20: constant.first = reader.Short(); break;
        case 9: case 10: case 11: case 12: case 17: case 18:
            constant.first = reader.Short();
            constant.second = reader.Short();
            break;
        case 15: reader.Take(3); break;
        default: throw std::invalid_argument("invalid class constant");
        }
    }
    return pool;
}

void SkipAttributes(Reader& reader) {
    const unsigned int count = reader.Short();
    for (unsigned int index = 0; index < count; ++index) {
        reader.Take(2);
        reader.Take(reader.Int());
    }
}

bool MatchesCall(Reader& operands, const std::vector<Constant>& pool, std::string_view expectedOwner,
                 std::string_view expectedName, std::string_view expectedSignature) {
    const auto& method = pool.at(operands.Short());
    const auto& owner = pool.at(method.first);
    const auto& type = pool.at(method.second);
    return method.tag == 10 && owner.tag == 7 && pool.at(owner.first).text == expectedOwner &&
        type.tag == 12 && pool.at(type.first).text == expectedName && pool.at(type.second).text == expectedSignature;
}

std::size_t ProfilerCall(std::string_view code, const std::vector<Constant>& pool) {
    // Verified 1.8.9 prefix: aload_0; getfield profiler; ldc_w "gui"; invokevirtual nt.a.
    constexpr std::size_t callOffset = 24;
    if (code.size() <= callOffset + 2 || code[17] != '\x2a' || code[18] != '\xb4' ||
        code[21] != '\x13' || code[callOffset] != '\xb6') {
        return 0;
    }
    Reader operands(code.substr(22, 5));
    const auto& label = pool.at(operands.Short());
    operands.Byte();
    if (label.tag != 8 || pool.at(label.first).text != "gui" ||
        !MatchesCall(operands, pool, "nt", "a", "(Ljava/lang/String;)V")) {
        return 0;
    }
    return callOffset;
}

std::size_t SprintResetCall(std::string_view code, const std::vector<Constant>& pool) {
    constexpr std::size_t offset = 339;
    if (code.size() <= offset + 2 || code[offset - 2] != '\x2a' || code[offset - 1] != '\x03' ||
        code[offset] != '\xb6') return 0;
    Reader operands(code.substr(offset + 1, 2));
    return MatchesCall(operands, pool, notch189PlayerBase, "d", "(Z)V") ? offset : 0;
}

std::size_t ReachConstant(std::string_view code, const std::vector<Constant>& pool) {
    constexpr std::size_t offset = 486;
    if (code.size() <= offset + 3 || code[offset] != '\x14' || code[offset + 3] != '\x97') return 0;
    Reader operands(code.substr(offset + 1, 2));
    const auto& limit = pool.at(operands.Short());
    return limit.tag == 6 && limit.first == 0x40080000 && limit.second == 0 ? offset : 0;
}

std::size_t VelocityCall(std::string_view code, const std::vector<Constant>& pool) {
    constexpr std::size_t offset = 54;
    if (code.size() <= offset + 2 || code[offset] != '\xb6' || code[offset - 1] != '\x6f') return 0;
    Reader operands(code.substr(offset + 1, 2));
    return MatchesCall(operands, pool, "pk", "i", "(DDD)V") ? offset : 0;
}

bool SlowdownConstantAt(std::string_view code, const std::vector<Constant>& pool, std::size_t offset) {
    if (code.size() <= offset + 3 || code[offset] != '\x13' || code[offset + 3] != '\x6a') return false;
    Reader operands(code.substr(offset + 1, 2));
    const auto& limit = pool.at(operands.Short());
    return limit.tag == 4 && limit.first == 0x3e4ccccd; // 0.2F
}

constexpr std::size_t secondSlowdown = 362;
std::size_t SlowdownConstant(std::string_view code, const std::vector<Constant>& pool) {
    return SlowdownConstantAt(code, pool, 347) && SlowdownConstantAt(code, pool, secondSlowdown) ? 347 : 0;
}

std::size_t BlockingTransforms(std::string_view code, const std::vector<Constant>& pool) {
    constexpr std::size_t offset = 218;
    if (code.size() <= offset + 8 || code.substr(offset - 2, 4) != "\x2a\x24\x0b\xb7" ||
        code.substr(offset + 4, 2) != "\x2a\xb7") return 0;
    Reader first(code.substr(offset + 2, 2));
    Reader second(code.substr(offset + 6, 2));
    return MatchesCall(first, pool, notch189ItemRenderer, "b", "(FF)V") &&
        MatchesCall(second, pool, notch189ItemRenderer, "d", "()V") ? offset : 0;
}

constexpr std::size_t liquidCall = 83;
std::size_t XrayRenderCalls(std::string_view code, const std::vector<Constant>& pool) {
    constexpr std::size_t model = 68;
    if (code.size() <= liquidCall + 2 || code[model] != '\xb6' || code[liquidCall] != '\xb6') return 0;
    Reader modelCall(code.substr(model + 1, 2));
    Reader liquid(code.substr(liquidCall + 1, 2));
    return MatchesCall(modelCall, pool, "bgf", "a", "(Ladq;Lboq;Lalz;Lcj;Lbfd;)Z") &&
        MatchesCall(liquid, pool, "bge", "a", "(Ladq;Lalz;Lcj;Lbfd;)Z") ? model : 0;
}

std::size_t OutgoingCall(std::string_view code, const std::vector<Constant>& pool) {
    if (code.size() != 9 || code[4] != '\x2b' || code[5] != '\xb6' || code[8] != '\xb1') return 0;
    Reader operands(code.substr(6, 2));
    return MatchesCall(operands, pool, "ek", "a", "(Lff;)V") ? 5 : 0;
}

std::size_t OpaqueCheck(std::string_view code, const std::vector<Constant>& pool) {
    if (code.size() != 20 || code.substr(0, 2) != "\x2a\xb4" || code[4] != '\x9a') return 0;
    Reader operands(code.substr(2, 2));
    const auto& field = pool.at(operands.Short());
    const auto& owner = pool.at(field.first);
    const auto& type = pool.at(field.second);
    if (field.tag != 9 || owner.tag != 7 || pool.at(owner.first).text != notch189PlayerBase ||
        type.tag != 12 || pool.at(type.first).text != notch189Sleeping.name ||
        pool.at(type.second).text != notch189Sleeping.signature) return 0;
    return 1;
}

std::size_t NoClipAssignment(std::string_view code, const std::vector<Constant>& pool) {
    // Replace only the spectator check that supplies the noClip field assignment.
    if (code.size() <= 8 || code.substr(0, 3) != "\x2a\x2a\xb6" || code[5] != '\xb5') return 0;
    Reader operands(code.substr(3, 5));
    if (!MatchesCall(operands, pool, notch189PlayerBase, notch189IsSpectator.name,
                     notch189IsSpectator.signature)) return 0;
    operands.Byte();
    const auto& field = pool.at(operands.Short());
    const auto& type = pool.at(field.second);
    return field.tag == 9 && type.tag == 12 && pool.at(type.first).text == notch189NoClip.name &&
        pool.at(type.second).text == notch189NoClip.signature ? 2 : 0;
}

Bytes PatchClass(std::string_view input, std::size_t targetIndex) {
    Reader reader(input);
    if (reader.Int() != 0xCAFEBABE) return {};
    reader.Take(4);
    const auto pool = ReadConstants(reader);
    const auto endOfPool = reader.position();
    if (pool.size() + 10 > 65535) return {};
    reader.Take(6);
    reader.Take(2 * reader.Short()); // interfaces
    const unsigned int fieldCount = reader.Short();
    for (unsigned int index = 0; index < fieldCount; ++index) {
        reader.Take(6);
        SkipAttributes(reader);
    }
    const unsigned int methodCount = reader.Short();
    for (unsigned int index = 0; index < methodCount; ++index) {
        reader.Take(2);
        const auto name = pool.at(reader.Short()).text;
        const auto descriptor = pool.at(reader.Short()).text;
        const unsigned int attributeCount = reader.Short();
        for (unsigned int attr = 0; attr < attributeCount; ++attr) {
            const auto attribute = pool.at(reader.Short()).text;
            const unsigned int size = reader.Int();
            const auto position = reader.position();
            const auto contents = reader.Take(size);
            const auto& target = targetIndex < std::size(targets)
                ? targets[targetIndex] : followups[targetIndex - std::size(targets)];
            if (name != target.method.name || descriptor != target.method.signature || attribute != "Code") {
                continue;
            }
            Reader body(contents);
            body.Take(4); // max stack and locals
            const auto codeLength = body.Int();
            const auto code = body.Take(codeLength);
            constexpr decltype(&ProfilerCall) find[]{
                ProfilerCall, SprintResetCall, ReachConstant, VelocityCall, SlowdownConstant, BlockingTransforms,
                XrayRenderCalls, OutgoingCall, OpaqueCheck, NoClipAssignment,
            };
            const auto offset = find[targetIndex](code, pool);
            if (!offset) return {};
            const auto call = position + 8 + offset;
            const auto extra = static_cast<unsigned int>(pool.size());
            const bool xray = find[targetIndex] == XrayRenderCalls;
            Bytes output(input.begin(), input.begin() + 8);
            U2(output, extra + (xray ? 10 : 6));
            output.insert(output.end(), input.begin() + 10, input.begin() + endOfPool);
            Utf(output, bridgeName);
            Class(output, extra);
            Utf(output, target.bridgeMethod);
            Utf(output, target.bridgeSignature);
            Pair(output, 12, extra + 2, extra + 3);
            Pair(output, 10, extra + 1, extra + 4);
            if (xray) {
                Utf(output, "renderLiquid");
                Utf(output, liquidDescriptor);
                Pair(output, 12, extra + 6, extra + 7);
                Pair(output, 10, extra + 1, extra + 8);
            }
            output.insert(output.end(), input.begin() + endOfPool, input.begin() + call);
            const bool blocking = find[targetIndex] == BlockingTransforms;
            if (blocking) {
                U1(output, 0x17); // fload 4, the vanilla swing-progress local
                U1(output, 4);
            }
            U1(output, 0xB8); // invokestatic; consumes the same stack operands as the original call.
            U2(output, extra + 5);
            if (blocking) output.insert(output.end(), 3, 0); // Keep bytecode offsets unchanged.
            output.insert(output.end(), input.begin() + call + (blocking ? 8 : 3), input.end());
            if (find[targetIndex] == SlowdownConstant) {
                const auto second = output.size() - input.size() + position + 8 + secondSlowdown;
                output[second] = 0xB8;
                output[second + 1] = static_cast<unsigned char>((extra + 5) >> 8);
                output[second + 2] = static_cast<unsigned char>(extra + 5);
            }
            if (xray) {
                const auto second = output.size() - input.size() + position + 8 + liquidCall;
                output[second] = 0xB8;
                output[second + 1] = static_cast<unsigned char>((extra + 9) >> 8);
                output[second + 2] = static_cast<unsigned char>(extra + 9);
            }
            return output;
        }
    }
    return {};
}

void JNICALL DispatchTick(JNIEnv* env, jclass) noexcept {
    if (tickHandler && !env->ExceptionCheck()) tickHandler(env);
}

void JNICALL DispatchBlockHit(JNIEnv* env, jclass, jobject renderer, jfloat progress, jfloat swing) noexcept {
    const OwnerCallback callback;
    if (blockHitEnabled && swing != 0.0F && !reportedBlockHit) {
        reportedBlockHit = true;
        Report("Blockhit rendered Vanilla sword blocking with swing progress\r\n");
    }
    env->CallVoidMethod(renderer, itemTransform, progress, blockHitEnabled ? swing : 0.0F);
    if (!env->ExceptionCheck()) env->CallVoidMethod(renderer, blockTransform);
}

void JNICALL DispatchOutgoing(JNIEnv* env, jclass, jobject manager, jobject packet) noexcept {
    const OwnerCallback callback;
    outgoingHandler(env, manager, packet);
}

jobject LoadOres(JNIEnv* env) noexcept {
    const LocalFrame frame(env);
    if (!CheckJni(env) || !frame) return nullptr;
    const jclass blocks = env->FindClass(notch189Blocks);
    if (!CheckJni(env) || !blocks) return nullptr;
    const jclass setClass = env->FindClass("java/util/HashSet");
    if (!CheckJni(env) || !setClass) return nullptr;
    const auto constructor = Method(env, setClass, {"<init>", "()V"});
    const auto add = Method(env, setClass, {"add", "(Ljava/lang/Object;)Z"});
    if (!constructor || !add) return nullptr;
    const jobject set = env->NewObject(setClass, constructor);
    if (!CheckJni(env) || !set) return nullptr;
    for (const auto& member : notch189XrayBlocks) {
        const auto field = StaticField(env, blocks, member);
        if (!field) return nullptr;
        const jobject block = env->GetStaticObjectField(blocks, field);
        if (!CheckJni(env) || !block) return nullptr;
        env->CallBooleanMethod(set, add, block);
        env->DeleteLocalRef(block);
        if (!CheckJni(env)) return nullptr;
    }
    const jobject global = env->NewGlobalRef(set);
    return CheckJni(env) ? global : nullptr;
}

} // namespace

void JNICALL TickHook::OnClassFileLoad(jvmtiEnv* jvmti, JNIEnv* env, jclass type, jobject,
                                       const char* name, jobject, jint length,
                                       const unsigned char* bytes, jint* outputLength,
                                       unsigned char** output) noexcept {
    if (!type || !name || length <= 0) return;
    const auto target = std::find_if(std::begin(targets), std::end(targets),
        [name](const HookTarget& candidate) { return std::strcmp(name, candidate.className) == 0; });
    if (target == std::end(targets)) return;
    const auto index = static_cast<std::size_t>(target - std::begin(targets));
    void* state = nullptr;
    if (jvmti->GetEnvironmentLocalStorage(&state) != JVMTI_ERROR_NONE || !state) return;
    auto& hook = *static_cast<TickHook*>(state);
    if (!env->IsSameObject(type, hook.targets_[index])) return;
    try {
        auto patched = PatchClass({reinterpret_cast<const char*>(bytes), static_cast<std::size_t>(length)}, index);
        for (std::size_t next = 0; next < std::size(followups) && !patched.empty(); ++next) {
            if (std::string_view(target->className) == followups[next].className) {
                patched = PatchClass({reinterpret_cast<const char*>(patched.data()), patched.size()},
                                     std::size(targets) + next);
            }
        }
        if (patched.empty() || jvmti->Allocate(static_cast<jlong>(patched.size()), output) != JVMTI_ERROR_NONE) return;
        std::memcpy(*output, patched.data(), patched.size());
        *outputLength = static_cast<jint>(patched.size());
        hook.applied_[index] = true;
    } catch (const std::exception&) {
        // An unfamiliar class file must remain untouched.
    }
}

bool TickHook::Install(JNIEnv* env, jvmtiEnv* jvmti, Handler handler, PacketHandler packets) noexcept {
    jvmti_ = jvmti;
    reportedBlockHit = false;
    const LocalFrame frame(env);
    if (!CheckJni(env) || !frame) return false;
    for (std::size_t index = 0; index < targets_.size(); ++index) {
        const jclass type = env->FindClass(targets[index].className);
        if (!CheckJni(env) || !type) return false;
        targets_[index] = static_cast<jclass>(env->NewGlobalRef(type));
        if (!CheckJni(env) || !targets_[index]) return false;
    }
    constexpr std::size_t itemRenderer = 5;
    itemTransform = Method(env, targets_[itemRenderer], notch189TransformItem);
    blockTransform = Method(env, targets_[itemRenderer], notch189TransformBlock);
    if (!itemTransform || !blockTransform) return false;

    jvmtiCapabilities capabilities{};
    capabilities.can_retransform_classes = 1;
    if (jvmti->AddCapabilities(&capabilities) != JVMTI_ERROR_NONE) return false;
    jclass bridge = env->FindClass(bridgeName.data());
    if (!CheckJni(env) || !bridge) {
        jobject loader = nullptr;
        if (jvmti->GetClassLoader(targets_.front(), &loader) != JVMTI_ERROR_NONE) return false;
        try {
            const auto bytes = MakeBridge();
            bridge = env->DefineClass(bridgeName.data(), loader,
                reinterpret_cast<const jbyte*>(bytes.data()), static_cast<jsize>(bytes.size()));
        } catch (const std::exception&) {
            return false;
        }
        if (!CheckJni(env) || !bridge) return false;
    }
    bridge_ = static_cast<jclass>(env->NewGlobalRef(bridge));
    if (!CheckJni(env) || !bridge_) return false;
    enabled_ = env->GetStaticFieldID(bridge_, "enabled", "Z");
    if (!CheckJni(env) || !enabled_) return false;
    keepSprint_ = env->GetStaticFieldID(bridge_, "keepSprint", "Z");
    if (!CheckJni(env) || !keepSprint_) return false;
    reach_ = env->GetStaticFieldID(bridge_, "reach", "D");
    if (!CheckJni(env) || !reach_) return false;
    velocity_ = env->GetStaticFieldID(bridge_, "velocityScale", "D");
    if (!CheckJni(env) || !velocity_) return false;
    slowdown_ = env->GetStaticFieldID(bridge_, "slowdown", "F");
    if (!CheckJni(env) || !slowdown_) return false;
    xray_ = env->GetStaticFieldID(bridge_, "visibleBlocks", "Ljava/util/Set;");
    if (!CheckJni(env) || !xray_) return false;
    ores_ = LoadOres(env);
    if (!ores_) return false;
    packetOwner_ = env->GetStaticFieldID(bridge_, "packetOwner", "Ljava/lang/Thread;");
    if (!CheckJni(env) || !packetOwner_) return false;
    freecamPlayer_ = env->GetStaticFieldID(bridge_, "freecamPlayer", "Lwn;");
    if (!CheckJni(env) || !freecamPlayer_) return false;
    SetReach(env, 3.0);
    SetVelocity(env, 1.0);
    SetSlowdown(env, 0.2F);

    const JNINativeMethod natives[]{
        {const_cast<char*>("tick"), const_cast<char*>("()V"), reinterpret_cast<void*>(DispatchTick)},
        {const_cast<char*>("blockHit"), const_cast<char*>(blockHitDescriptor), reinterpret_cast<void*>(DispatchBlockHit)},
        {const_cast<char*>("outgoingPacket"), const_cast<char*>(packetDescriptor), reinterpret_cast<void*>(DispatchOutgoing)},
    };
    const jint registered = env->RegisterNatives(bridge_, natives, static_cast<jint>(std::size(natives)));
    if (!CheckJni(env) || registered != JNI_OK) return false;
    jvmtiEventCallbacks callbacks{};
    callbacks.ClassFileLoadHook = OnClassFileLoad;
    if (jvmti->SetEnvironmentLocalStorage(this) != JVMTI_ERROR_NONE ||
        jvmti->SetEventCallbacks(&callbacks, sizeof(callbacks)) != JVMTI_ERROR_NONE ||
        jvmti->SetEventNotificationMode(JVMTI_ENABLE, JVMTI_EVENT_CLASS_FILE_LOAD_HOOK, nullptr) != JVMTI_ERROR_NONE) {
        return false;
    }
    const auto result = jvmti->RetransformClasses(static_cast<jint>(targets_.size()), targets_.data());
    jvmti->SetEventNotificationMode(JVMTI_DISABLE, JVMTI_EVENT_CLASS_FILE_LOAD_HOOK, nullptr);
    if (result != JVMTI_ERROR_NONE ||
        !std::all_of(applied_.begin(), applied_.end(), [](bool applied) { return applied; })) return false;

    tickHandler = handler;
    outgoingHandler = packets;
    env->SetStaticBooleanField(bridge_, enabled_, JNI_TRUE);
    return CheckJni(env);
}

void TickHook::SetKeepSprint(JNIEnv* env, bool enabled) noexcept {
    if (!keepSprint_ || env->ExceptionCheck()) return;
    env->SetStaticBooleanField(bridge_, keepSprint_, enabled ? JNI_TRUE : JNI_FALSE);
    CheckJni(env);
}

void TickHook::SetReach(JNIEnv* env, double distance) noexcept {
    if (!reach_ || env->ExceptionCheck()) return;
    env->SetStaticDoubleField(bridge_, reach_, distance);
    CheckJni(env);
}

void TickHook::SetVelocity(JNIEnv* env, double multiplier) noexcept {
    if (!velocity_ || env->ExceptionCheck()) return;
    env->SetStaticDoubleField(bridge_, velocity_, multiplier);
    CheckJni(env);
}

void TickHook::SetSlowdown(JNIEnv* env, float multiplier) noexcept {
    if (!slowdown_ || env->ExceptionCheck()) return;
    env->SetStaticFloatField(bridge_, slowdown_, multiplier);
    CheckJni(env);
}

void TickHook::SetBlockhit(bool enabled) noexcept {
    blockHitEnabled = enabled;
}

void TickHook::SetXray(JNIEnv* env, bool enabled) noexcept {
    if (!xray_ || env->ExceptionCheck()) return;
    env->SetStaticObjectField(bridge_, xray_, enabled ? ores_ : nullptr);
    CheckJni(env);
}

void TickHook::SetOutgoing(JNIEnv* env, bool enabled) noexcept {
    if (!packetOwner_ || env->ExceptionCheck()) return;
    jthread owner = nullptr;
    if (enabled && jvmti_->GetCurrentThread(&owner) != JVMTI_ERROR_NONE) return;
    env->SetStaticObjectField(bridge_, packetOwner_, owner);
    if (owner) env->DeleteLocalRef(owner);
    CheckJni(env);
}

void TickHook::SetFreecamPlayer(JNIEnv* env, jobject player) noexcept {
    if (!freecamPlayer_ || env->ExceptionCheck()) return;
    env->SetStaticObjectField(bridge_, freecamPlayer_, player);
    CheckJni(env);
}

bool TickHook::Remove(JNIEnv* env) noexcept {
    if (!jvmti_) return true;
    if (env->ExceptionCheck()) return false;
    if (enabled_) {
        env->SetStaticBooleanField(bridge_, enabled_, JNI_FALSE);
        if (!CheckJni(env)) return false;
    }
    SetKeepSprint(env, false);
    SetReach(env, 3.0);
    SetVelocity(env, 1.0);
    SetSlowdown(env, 0.2F);
    SetBlockhit(false);
    SetXray(env, false);
    SetOutgoing(env, false);
    SetFreecamPlayer(env, nullptr);
    tickHandler = nullptr;
    outgoingHandler = nullptr;
    const auto disable = jvmti_->SetEventNotificationMode(JVMTI_DISABLE, JVMTI_EVENT_CLASS_FILE_LOAD_HOOK, nullptr);
    if (std::any_of(applied_.begin(), applied_.end(), [](bool applied) { return applied; }) &&
        (disable != JVMTI_ERROR_NONE ||
         jvmti_->RetransformClasses(static_cast<jint>(targets_.size()), targets_.data()) != JVMTI_ERROR_NONE)) {
        return false;
    }
    jvmti_->SetEnvironmentLocalStorage(nullptr);
    if (bridge_) {
        if (enabled_ && env->UnregisterNatives(bridge_) != JNI_OK) return false;
        env->DeleteGlobalRef(bridge_);
    }
    for (const jclass target : targets_) {
        if (target) env->DeleteGlobalRef(target);
    }
    if (ores_) env->DeleteGlobalRef(ores_);
    itemTransform = blockTransform = nullptr;
    *this = {};
    return true;
}

} // namespace minecraft_native
