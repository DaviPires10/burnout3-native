// results_name_fix.h -- func_00450EF0 (the race results table's text for one stat column): its name column read as retail.
//
// gh40 (issue #40: MULTIPLAYER > RACE, a crash as both players' results came up). The generated function (the decomp's
// draft, src/nonmatching/func_00450EF0.cpp) answers column kind 2 (the car's name) with
//   CB3Strings::GetString(&D_0051BA44, s3->field_0 + 0x25F)
// where s3 is the player's record in the world (D_00522660 + player * 0x27D0 + 0x12C410) and field_0 an int. Retail reads
// a signed halfword there [C retail 0x451060: lh $v0, 0x0($s3)]. After a split-screen race the halfword after it is
// 0xFFFF, so the draft's id was 0xFFFF0261 (-64928) instead of 0x261: a string pointer from past the table, and the
// first read of its text stopped the game ("native read of 2 bytes at 1B20xxxx (outside RAM...)"). A one-player race has
// 0 there (the draft's id is retail's), so only the split-screen results reached it.
//
// The fix (port layer, until the draft reads a short there): for kind 2 offline (the port never runs online, D_01E65499
// 0), the halfword after the record's field_0 holds its sign extension for the length of the game's own call, then
// is put back: the draft's 32-bit read is then retail's 16-bit one, the same calls in the same order. Every other kind
// runs the game's function untouched. B3NATIVE_RESULTS_NAME_FIX=0: off.
#ifndef B3NATIVE_RESULTS_NAME_FIX_H
#define B3NATIVE_RESULTS_NAME_FIX_H

#include "b3host/call.h"
#include "b3host/host.h"
#include "hook_table.h"
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace b3native {

class ResultsNameFix {
public:
    static bool requested() {
        const char* e = std::getenv("B3NATIVE_RESULTS_NAME_FIX");
        return !(e && e[0] == '0' && e[1] == 0);
    }
    bool install(HookTable& hooks) {
        if (!hooks.has_row(kColumnText)) return false;
        std::string error;
        std::vector<Hook> specs = {{kColumnText, HookLayer::kPort, &entry, &next_}};
        if (!hooks.install("port:results_name_fix", specs, &error)) {
            std::fprintf(stderr, "results_name_fix: %s\n", error.c_str());
            return false;
        }
        instance() = this;
        return true;
    }
    std::uint64_t fixed() const { return fixed_; }

    // the record's field_0 as retail reads it, and the halfword the draft reads with it (tests)
    static constexpr b3host::gaddr record(std::uint32_t player) { return kRecords + player * kRecordStride; }

private:
    static constexpr b3host::gaddr kColumnText = 0x00450EF0u;   // func_00450EF0(self, column, kind, player)
    static constexpr b3host::gaddr kOnline = 0x01E65499u;       // D_01E65499: the online flag (the port: 0)
    static constexpr b3host::gaddr kRecords = 0x00522660u + 0x0012C410u;
    static constexpr std::uint32_t kRecordStride = 0x27D0u;
    static constexpr std::uint32_t kKindName = 2;

    static ResultsNameFix*& instance() { static ResultsNameFix* p = nullptr; return p; }
    static void entry(const b3host::CallArgs& c, b3host::CallResult& r) {
        ResultsNameFix& m = *instance();
        const std::uint32_t kind = c.gpr[2].w[0], player = c.gpr[3].w[0];   // (self, column, kind, player)
        if (kind != kKindName || player > 7u || b3host::load<std::uint8_t>(kOnline) != 0) {
            m.next_(c, r);
            return;
        }
        const b3host::gaddr hi = record(player) + 2u;
        const std::uint16_t was = b3host::load<std::uint16_t>(hi);
        const std::uint16_t ext = (b3host::load<std::uint16_t>(record(player)) & 0x8000u) ? 0xFFFFu : 0u;
        if (was == ext) {   // the draft's read is retail's already (a one-player race)
            m.next_(c, r);
            return;
        }
        b3host::store<std::uint16_t>(hi, ext);
        m.next_(c, r);
        b3host::store<std::uint16_t>(hi, was);
        if (m.fixed_++ == 0) {
            std::printf("results_name_fix: the results' car name of player %u read as retail (its record's next halfword %04X "
                        "held as %04X for the call)\n", unsigned(player + 1), unsigned(was), unsigned(ext));
            std::fflush(stdout);
        }
    }

    void (*next_)(const b3host::CallArgs&, b3host::CallResult&) = nullptr;
    std::uint64_t fixed_ = 0;
};

}  // namespace b3native

#endif
