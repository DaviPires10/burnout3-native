// vu0_capture.h -- VU0 launch records (vu0cap, 1.4.1): a launch's architectural state and data memory before and after,
// written by a native run with B3_VU0_CAPTURE=<file> (Vu0Unit::call, vu0_unit.cpp) and re-run by tools/native/vu0_replay
// on another build of the generated programs (aarch64 under qemu-aarch64, a Mac, B3_VU0_FLOAT=ref, a changed generator),
// which compares its result with the record's.
// A capture holds the game's VU0 data memory: it is game-derived data. Keep it under build/ (never committed); the replay
// prints counts and field names only.
// Records are raw little-endian structs (the port's targets are all little-endian, LP64 or LLP64: the same layout).
#ifndef B3NATIVE_VU0_CAPTURE_H
#define B3NATIVE_VU0_CAPTURE_H

#include "vu0_aot_rt.h"

#include <cstdint>
#include <cstring>
#include <string>

namespace b3native::vu0cap {

inline constexpr char kMagic[8] = {'B', '3', 'V', 'U', '0', 'C', 'P', '1'};

struct Regs {   // vu0aot::Core's architectural fields (not its stats)
    std::uint32_t vf[32][4];
    std::uint16_t vi[16];
    std::uint32_t acc[4];
    std::uint32_t I, Q, P, R, mac, status, clip, tpc;
};
static_assert(sizeof(Regs) == 592, "vu0cap::Regs: no padding");

struct Record {
    char image[16];       // the generated image's name (vu0aot::Image::name), NUL-padded
    std::uint32_t entry;  // the VCALLMS entry (pair), & 511
    std::uint32_t pad;
    Regs pre;
    std::uint32_t pre_data[256 * 4];
    Regs post;
    std::uint32_t post_data[256 * 4];
};
static_assert(sizeof(Record) == 24 + 2 * (592 + 4096), "vu0cap::Record: no padding");

inline void to_regs(const vu0aot::Core& c, Regs& r) {
    std::memcpy(r.vf, c.vf, sizeof r.vf);
    std::memcpy(r.vi, c.vi, sizeof r.vi);
    std::memcpy(r.acc, c.acc, sizeof r.acc);
    r.I = c.I; r.Q = c.Q; r.P = c.P; r.R = c.R;
    r.mac = c.mac; r.status = c.status; r.clip = c.clip; r.tpc = c.tpc;
}
inline void from_regs(const Regs& r, vu0aot::Core& c) {
    std::memcpy(c.vf, r.vf, sizeof c.vf);
    std::memcpy(c.vi, r.vi, sizeof c.vi);
    std::memcpy(c.acc, r.acc, sizeof c.acc);
    c.I = r.I; c.Q = r.Q; c.P = r.P; c.R = r.R;
    c.mac = r.mac; c.status = r.status; c.clip = r.clip; c.tpc = r.tpc;
}

// The first field a replayed launch differs in from the record ("" when equal): the fields and the STATUS mask of
// Vu0Unit's check (vu0_unit.cpp first_difference). A name only, no values (the values are the game's).
inline std::string first_difference(const Regs& want, const std::uint32_t* want_data, const vu0aot::Core& got, const std::uint32_t* got_data) {
    for (unsigned r = 1; r < 32; ++r)
        for (unsigned l = 0; l < 4; ++l)
            if (want.vf[r][l] != got.vf[r][l]) return "vf" + std::to_string(r) + "[" + std::to_string(l) + "]";
    for (unsigned r = 1; r < 16; ++r)
        if (want.vi[r] != got.vi[r]) return "vi" + std::to_string(r);
    for (unsigned l = 0; l < 4; ++l)
        if (want.acc[l] != got.acc[l]) return "acc[" + std::to_string(l) + "]";
    if (want.Q != got.Q) return "Q";
    if (want.I != got.I) return "I";
    if (want.P != got.P) return "P";
    if (want.R != got.R) return "R";
    if (want.mac != got.mac) return "MAC";
    if ((want.status & 0xC30u) != (got.status & 0xC30u)) return "STATUS";   // vu0flags: the I / D bits and their sticky copies
    if (want.clip != got.clip) return "CLIP";
    for (unsigned k = 0; k < 256 * 4; ++k)
        if (want_data[k] != got_data[k]) return "data qword " + std::to_string(k / 4);
    if (want.tpc != got.tpc) return "tpc";
    return "";
}

}  // namespace b3native::vu0cap

#endif
