// sound_guard.h -- a car's engine sound that names a wave its sound bank does not hold no longer crashes the game.
//
// A race car's engine sound model (CB3SoundESMHigh for the player's car, CB3SoundESMLow for the others) is made of two
// files of the same car (CB3SoundESMHigh/Low::Prepare -> func_00288960): its wave list from the car's model data (.BGV
// +0x16DC high / +0x16E0 low: +0x3C entries of 16 bytes {wave id, ..., +0xD type & 0xF}, x count at +0x40) and its
// bank, LoadBank(the car's path + "HWD" / "LWD"). Starting it looks every listed wave up in that bank
// (CB3SoundESMHigh::Start 0x287C40: the type 0 entries, real voices; func_002875D0, the low model's: every entry,
// virtual voices) and starts a voice with the result unchecked: CGtSoundBank::FindWave 0x383A70 returns 0 for an id
// the bank lacks and CGtSoundRealVoice::Start 0x3856D0 / CGtSoundVirtualVoice::Start 0x387A90 read the wave's +0x8: a
// fatal read of address 8. Retail's own files always match; a mod's car whose .BGV and .HWD / .LWD do not (a bug
// report: a community mod's cars, about 3 % of them) crashed the game at the race's start.
//
// The guard (port layer; with matching files it only reads memory and calls the game's functions unchanged, so the
// default game's runs are untouched):
// - before each engine sound model's start, each wave it will look up is looked up the game's way (the bank's sorted
//   table, by memory reads); one the bank lacks is replaced in the wave list (the car's loaded model data) by the
//   first wave the bank holds, so the car still sounds from its own bank; one log line per replaced wave;
// - the last resort, for a bank with no wave at all or any other caller: a voice started with no wave gets a global
//   bank's turbo turbine wave (retail's own fallback for the turbo entry, CB3SoundESMHigh::Start case 2) or else a
//   global bank's first wave, or is not started when there is none; a log line (the first 8).
// B3NATIVE_SOUND_GUARD=0: off; =voices: the last resort only (the test of it: the wave lists left as they are).
#ifndef B3NATIVE_SOUND_GUARD_H
#define B3NATIVE_SOUND_GUARD_H

#include "b3host/call.h"
#include "b3host/host.h"
#include "hook_table.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace b3native {

class SoundGuard {
public:
    static bool requested() {
        const char* e = std::getenv("B3NATIVE_SOUND_GUARD");
        return !(e && e[0] == '0' && e[1] == 0);
    }
    bool install(HookTable& hooks) {
        for (b3host::gaddr a : {kStartHigh, kStartLow, kRealStart, kVirtualStart})
            if (!hooks.has_row(a)) return false;
        std::string error;
        std::vector<Hook> specs = {{kStartHigh, HookLayer::kPort, &start_high, &high_next_},
                                   {kStartLow, HookLayer::kPort, &start_low, &low_next_},
                                   {kRealStart, HookLayer::kPort, &real_start, &real_next_},
                                   {kVirtualStart, HookLayer::kPort, &virtual_start, &virtual_next_}};
        if (!hooks.install("port:sound_guard", specs, &error)) {
            std::fprintf(stderr, "sound_guard: %s\n", error.c_str());
            return false;
        }
        instance() = this;
        const char* e = std::getenv("B3NATIVE_SOUND_GUARD");
        voices_only_ = e && std::string(e) == "voices";
        return true;
    }
    std::uint64_t replaced() const { return replaced_; }
    std::uint64_t empty_voices() const { return empty_; }

    // CGtSoundBank::FindWave(id, false) 0x383A70 by memory reads: a binary search of the bank's table (+0x0, 16 bytes
    // each: the id first; count at +0x3A9, signed) by the ids less their last two characters (func_0021AD60(id, 0, 9):
    // id - id % gaGtIDCharacterMasks[2]); 0 when not there
    static b3host::gaddr find_wave(b3host::gaddr bank, std::uint64_t id) {
        if (id == 0 || bank == 0) return 0;
        const int count = b3host::load<std::int8_t>(bank + 0x3A9u);
        const std::uint64_t m = b3host::load<std::uint64_t>(kIdMasks + 8u * 2u);
        auto key = [m](std::uint64_t v) { return m ? v - v % m : v; };
        const std::uint64_t k = key(id);
        int lo = 0, hi = count - 1;
        while (lo <= hi) {
            const int mid = (hi + lo) >> 1;
            const std::uint64_t e = key(b3host::load<std::uint64_t>(bank + 16u * std::uint32_t(mid)));
            if (k < e) hi = mid - 1;
            else if (e < k) lo = mid + 1;
            else return bank + 16u * std::uint32_t(mid);
        }
        return 0;
    }
    // GtIDUnCompress 0x21ADF0: the 12 characters of an id (base 40)
    static std::string id_name(std::uint64_t id) {
        char out[13];
        for (int i = 11; i >= 0; --i) {
            const int r = int(id % 40u);
            out[i] = r == 39 ? '_' : r >= 13 ? char(r + 0x34) : r >= 3 ? char(r + 0x2D) : r == 2 ? '/' : r == 1 ? '-' : ' ';
            id /= 40u;
        }
        out[12] = 0;
        std::string s(out);
        while (!s.empty() && s.back() == ' ') s.pop_back();
        return s;
    }

private:
    static constexpr b3host::gaddr kStartHigh = 0x00287C40u;      // CB3SoundESMHigh::Start()
    static constexpr b3host::gaddr kStartLow = 0x002875D0u;       // the low model's start (func_002875D0)
    static constexpr b3host::gaddr kRealStart = 0x003856D0u;      // CGtSoundRealVoice::Start(const CGtSoundVoiceParams*)
    static constexpr b3host::gaddr kVirtualStart = 0x00387A90u;   // CGtSoundVirtualVoice::Start(const CGtSoundVoiceParams*)
    static constexpr b3host::gaddr kBankManager = 0x01E75648u;
    static constexpr b3host::gaddr kTurboTurbine = 0x004BF490u;      // kWaveIdTurboTurbine
    static constexpr b3host::gaddr kIdMasks = 0x004B9C20u;           // gaGtIDCharacterMasks (13 x u64)
    static SoundGuard*& instance() { static SoundGuard* p = nullptr; return p; }

    static void start_high(const b3host::CallArgs& c, b3host::CallResult& r) {
        SoundGuard& g = *instance();
        g.check_model(c.gpr[0].w[0], true);
        g.high_next_(c, r);
    }
    static void start_low(const b3host::CallArgs& c, b3host::CallResult& r) {
        SoundGuard& g = *instance();
        g.check_model(c.gpr[0].w[0], false);
        g.low_next_(c, r);
    }
    static void real_start(const b3host::CallArgs& c, b3host::CallResult& r) {
        SoundGuard& g = *instance();
        if (g.check_voice(c.gpr[1].w[0], "real")) g.real_next_(c, r);
    }
    static void virtual_start(const b3host::CallArgs& c, b3host::CallResult& r) {
        SoundGuard& g = *instance();
        if (g.check_voice(c.gpr[1].w[0], "virtual")) g.virtual_next_(c, r);
    }

    // the model (+0x20 the car's id, +0x28 its bank, +0x2C its wave list): every wave the start will look up
    void check_model(b3host::gaddr self, bool high) {
        if (voices_only_) return;
        // (Fable's review: the model's pointers masked to main RAM, as the port's other guest pointers)
        const b3host::gaddr bank = b3host::load<std::uint32_t>(self + 0x28u) & 0x01FFFFFFu, list = b3host::load<std::uint32_t>(self + 0x2Cu) & 0x01FFFFFFu;
        if (bank == 0 || list == 0) return;
        const unsigned n = b3host::load<std::uint8_t>(list + 0x40u);
        const b3host::gaddr ents = b3host::load<std::uint32_t>(list + 0x3Cu) & 0x01FFFFFFu;
        for (unsigned i = 0; i < n; ++i) {
            const b3host::gaddr e = ents + 16u * i;
            if (high && (b3host::load<std::uint8_t>(e + 0xDu) & 0xFu) != 0) continue;   // (the high model: real voices only)
            const std::uint64_t id = b3host::load<std::uint64_t>(e);
            if (find_wave(bank, id) != 0) continue;
            const int count = b3host::load<std::int8_t>(bank + 0x3A9u);
            std::uint64_t use = 0;
            for (int k = 0; k < count && use == 0; ++k) {
                const std::uint64_t w = b3host::load<std::uint64_t>(bank + 16u * std::uint32_t(k));
                if (find_wave(bank, w) != 0) use = w;
            }
            const std::string car = id_name(b3host::load<std::uint64_t>(self + 0x20u));
            if (use != 0) {
                b3host::store<std::uint64_t>(e, use);
                ++replaced_;
                std::printf("sound_guard: car %s: engine wave %s is not in its %s bank (%s): using %s (the car's model and sound "
                            "files do not match: a mod's?)\n",
                            car.c_str(), id_name(id).c_str(), high ? "high" : "low", high ? ".HWD" : ".LWD", id_name(use).c_str());
            } else {
                std::printf("sound_guard: car %s: engine wave %s is not in its %s bank (%s), which holds no wave: the voice gets "
                            "the default wave\n",
                            car.c_str(), id_name(id).c_str(), high ? "high" : "low", high ? ".HWD" : ".LWD");
            }
            std::fflush(stdout);
        }
    }

    // a wave the game keeps loaded: the turbo turbine from a global bank (CGtSoundBankManager::FindWave 0x383F60's
    // walk: the manager's +0x38 list, {next, -, the bank at +8}, the banks with +0x3AA set), else the first wave of the
    // first global bank that has one; 0 when there is none
    static b3host::gaddr default_wave(bool* turbine) {
        const std::uint64_t id = b3host::load<std::uint64_t>(kTurboTurbine);
        b3host::gaddr first = 0;
        int guard = 0;
        for (b3host::gaddr l = b3host::load<std::uint32_t>(kBankManager + 0x38u) & 0x01FFFFFFu; l != 0 && guard < 256;
             l = b3host::load<std::uint32_t>(l) & 0x01FFFFFFu, ++guard) {
            const b3host::gaddr bank = l + 8u;
            if (b3host::load<std::uint8_t>(bank + 0x3AAu) == 0) continue;
            if (const b3host::gaddr w = find_wave(bank, id)) { *turbine = true; return w; }
            if (first == 0 && b3host::load<std::int8_t>(bank + 0x3A9u) > 0) first = bank;
        }
        *turbine = false;
        return first;
    }

    // a voice's parameters (+0x18 the wave): none -> default_wave, else the voice is not started
    bool check_voice(b3host::gaddr params, const char* kind) {
        if (b3host::load<std::uint32_t>(params + 0x18u) != 0) return true;
        bool turbine = false;
        const b3host::gaddr w = default_wave(&turbine);
        if (empty_++ < 8) {
            std::printf("sound_guard: a %s voice started with no wave (a sound bank without the wave asked for): %s\n", kind,
                        !w ? "not started" : turbine ? "the turbo turbine wave instead" : "a global bank's first wave instead");
            std::fflush(stdout);
        }
        if (w == 0) return false;
        b3host::store<std::uint32_t>(params + 0x18u, w);
        return true;
    }

    HookEntry high_next_ = nullptr, low_next_ = nullptr, real_next_ = nullptr, virtual_next_ = nullptr;
    std::uint64_t replaced_ = 0, empty_ = 0;
    bool voices_only_ = false;
};

}  // namespace b3native

#endif
