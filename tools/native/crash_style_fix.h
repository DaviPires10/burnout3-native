// crash_style_fix.h -- issue #28: player 2's CRASHBREAKER pop-up taken down in its own HUD scene, as retail does.
//
// The crash HUD's pop-up counter (CB3HUDCrashStyle: player 1's _gCrashStyleComponentP1 0x0066AFE0, player 2's
// 0x0066C0A0) is updated by func_003A3250 (a virtual, vtable 0x4DF548), whose first branch, once the player's car is
// crashing (physics +0x210) with its Crashbreaker no longer armed (+0x4586 clear: it went off) and the counter at 0
// (func_003CC910), destroys the pop-up's four objects (+0x20, +0x2C at layer +0x10; +0x24, +0x28 at layer +0x10 + 1) in
// the component's scene and clears the four fields [C retail 0x3A34AC..0x3A3528]. The scene is the scenes array at +0x4
// indexed by the component's +0x1C, 0x70 bytes each, plus 0x14 (`sll 3; subu; sll 4`: index x 0x70). The generated
// function (the decomp's draft, src/nonmatching/func_003A3250.cpp) declares the element as 0x14 bytes before a 0x70-byte
// CGt2dScene, 0x84 in all, so for index 1 (player 2's pop-up in a split-screen Crash mode: TEAM CRUSH, DOUBLE IMPACT)
// it reaches 0x14 bytes past the scene and DestructObject follows a float as a pointer: a fatal guest pointer
// (offscreen: "address 43E50030"), the game gone as player 2's Crashbreaker went off. Index 0 is the same both ways, so
// player 1 and every one-player race were never affected.
//
// The fix (port layer, until the decomp's draft has the 0x70 element): a wrapper that, for a component of index other
// than 0 whose teardown is due, makes retail's four DestructObject calls (0x1D7560) on the right scene, clears the four
// fields and returns; every other call is the generated function's, untouched. HUD only (no gameplay state).
// B3NATIVE_CRASH_STYLE_FIX=0: off.
#ifndef B3NATIVE_CRASH_STYLE_FIX_H
#define B3NATIVE_CRASH_STYLE_FIX_H

#include "b3host/call.h"
#include "b3host/host.h"
#include "hook_table.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace b3native {

// The retail scene of a component's teardown: +0x4's scenes, 0x70 bytes each, by +0x1C, and 0x14 into it
inline std::uint32_t crash_style_scene(std::uint32_t scenes, int index) { return scenes + 0x70u * std::uint32_t(index) + 0x14u; }

class CrashStyleFix {
public:
    static bool requested() {
        const char* e = std::getenv("B3NATIVE_CRASH_STYLE_FIX");
        return !(e && e[0] == '0' && e[1] == 0);
    }
    bool install(HookTable& hooks) {
        for (b3host::gaddr a : {kUpdate, kDestruct, kCounter})
            if (!hooks.has_row(a)) return false;
        std::string error;
        std::vector<Hook> specs = {{kUpdate, HookLayer::kPort, &update, &next_}};
        if (!hooks.install("port:crash_style_fix", specs, &error)) {
            std::fprintf(stderr, "crash_style_fix: %s\n", error.c_str());
            return false;
        }
        instance() = this;
        return true;
    }
    std::uint64_t fixed() const { return fixed_; }

private:
    static constexpr b3host::gaddr kUpdate = 0x003A3250u;     // the pop-up's update (func_003A3250)
    static constexpr b3host::gaddr kDestruct = 0x001D7560u;   // CGt2dScene::DestructObject(int layer, CGt2dObject*)
    static constexpr b3host::gaddr kCounter = 0x003CC910u;    // func_003CC910(&D_0064CE40, player): the counter
    static constexpr b3host::gaddr kCounterSelf = 0x0064CE40u;
    static constexpr b3host::gaddr kPlayerPhysics = 0x0055EFECu;   // D_0055EFEC[player] (0x30 each): the physics
    static CrashStyleFix*& instance() { static CrashStyleFix* p = nullptr; return p; }

    static void update(const b3host::CallArgs& c, b3host::CallResult& r) {
        CrashStyleFix& f = *instance();
        const b3host::gaddr self = c.gpr[0].w[0];
        const int index = b3host::load<std::int8_t>(self + 0x1Cu);
        if (index == 0 || b3host::load<std::uint32_t>(self + 0x20u) == 0) { f.next_(c, r); return; }
        // the draft's (and retail's) test, read the same way: the player (the score's car +0x19AC), its physics, the counter
        const b3host::gaddr score = b3host::load<std::uint32_t>(self + 0x30u);
        const b3host::gaddr car = score ? b3host::load<std::uint32_t>(score + 0xC8u) : 0;
        if (car == 0) { f.next_(c, r); return; }
        const int player = b3host::load<std::int8_t>(car + 0x19ACu);
        const b3host::gaddr phys = b3host::load<std::uint32_t>(kPlayerPhysics + 0x30u * std::uint32_t(player));
        if (phys == 0 || b3host::load<std::uint8_t>(phys + 0x4586u) != 0 || b3host::load<std::uint8_t>(phys + 0x210u) == 0 ||
            b3host::call_guest<int>(kCounter, kCounterSelf, player) != 0) {
            f.next_(c, r);
            return;
        }
        const b3host::gaddr scene = crash_style_scene(b3host::load<std::uint32_t>(self + 0x4u), index);
        const int layer = b3host::load<std::int16_t>(self + 0x10u);
        b3host::call_guest<void>(kDestruct, scene, layer, b3host::load<std::uint32_t>(self + 0x20u));
        b3host::call_guest<void>(kDestruct, scene, layer, b3host::load<std::uint32_t>(self + 0x2Cu));
        b3host::call_guest<void>(kDestruct, scene, layer + 1, b3host::load<std::uint32_t>(self + 0x24u));
        b3host::call_guest<void>(kDestruct, scene, layer + 1, b3host::load<std::uint32_t>(self + 0x28u));
        for (b3host::gaddr o : {0x20u, 0x2Cu, 0x24u, 0x28u}) b3host::store<std::uint32_t>(self + o, 0);
        if (f.fixed_++ < 4) {
            std::printf("crash_style_fix: player %d's CRASHBREAKER pop-up taken down in its own scene (%08X, index %d)\n", player + 1,
                        scene, index);
            std::fflush(stdout);
        }
        (void)r;   // (a void function: nothing returned)
    }

    HookEntry next_ = nullptr;
    std::uint64_t fixed_ = 0;
};

}  // namespace b3native

#endif
