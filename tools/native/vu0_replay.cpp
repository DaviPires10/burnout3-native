// vu0_replay -- re-run captured VU0 launches (vu0cap, 1.4.1; src/native/vu0_capture.h) on this build's generated
// programs and compare each result with the record's: registers, flags (STATUS's checked bits), data memory, TPC.
// The exact check of the generated programs on a platform where native_play's B3_VU0_AOT=check cannot run: aarch64 under
// qemu-aarch64 (tools/mac/cross_check.sh), a Mac, or a changed generator / float path on x86.
//   B3_VU0_CAPTURE=build/vu0.cap B3_VU0_AOT=check <native_play run>      (a dev build, VU0_INTERP=1: the interpreter's results)
//   build/vu0_replay build/vu0.cap                                          (B3_VU0_FLOAT=ref: the generated programs on ref)
// The capture holds the game's VU0 data (game-derived: keep it under build/, never commit it); the replay prints counts
// and field names only. Exit 0: every record replayed, none differ.
#include "vu0_capture.h"

#include "b3host/fenv.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <optional>
#include <string>

// the generated programs' runaway guards call b3host::fatal; this tool links no host library
[[noreturn]] void b3host::fatal(const std::string& m) {
    std::fprintf(stderr, "vu0_replay: %s\n", m.c_str());
    std::exit(1);
}

namespace {

using namespace b3native;

const char* float_path() {
    if (!b3fp::vufast::kHw) return "ref (B3_VU0_FLOAT=ref)";
#if defined(B3FP_VUFAST4_SIMD) && defined(__aarch64__)
    return "hw, four-lane NEON";
#elif defined(B3FP_VUFAST4_SIMD)
    return "hw, four-lane SSE2";
#else
    return "hw, lane by lane";
#endif
}

// as Vu0Unit's run_generated: the environment set here, the program entered through the image's pointer
[[gnu::noinline]] bool run(const vu0aot::Image& img, vu0aot::Core& c, std::uint32_t* data, std::uint32_t entry) {
    [[maybe_unused]] std::optional<b3host::Ps2FloatEnv> fenv;
#if defined(B3HOST_HAVE_PS2_FLOAT_ENV)
    if (b3fp::vufast::kHw) fenv.emplace();
#endif
    return img.run(c, data, entry);
}

struct Count { std::uint64_t n = 0, bad = 0; };

}  // namespace

int main(int argc, char** argv) {
    if (argc != 2) {
        std::fprintf(stderr, "usage: vu0_replay <capture file (B3_VU0_CAPTURE)>\n");
        return 2;
    }
    std::FILE* f = std::fopen(argv[1], "rb");
    char magic[sizeof vu0cap::kMagic];
    if (!f || std::fread(magic, sizeof magic, 1, f) != 1 || std::memcmp(magic, vu0cap::kMagic, sizeof magic) != 0) {
        std::fprintf(stderr, "vu0_replay: %s: not a VU0 capture (B3_VU0_CAPTURE, %.8s)\n", argv[1], vu0cap::kMagic);
        return 2;
    }
    unsigned n_images = 0;
    const vu0aot::Image* images = vu0aot::images(&n_images);
    std::map<std::string, const vu0aot::Image*> by_name;
    for (unsigned k = 0; k < n_images; ++k) by_name[images[k].name] = &images[k];

    auto rec = std::make_unique<vu0cap::Record>();
    std::map<std::string, Count> per_image;
    std::uint64_t total = 0, bad = 0, unknown = 0, refused = 0;
    alignas(16) std::uint32_t data[256 * 4];
    bool trailing = false;   // the file ends part-way through a record (a capture cut short: the run killed, a full disk)
    for (;;) {
        const std::size_t got = std::fread(rec.get(), 1, sizeof *rec, f);
        if (got != sizeof *rec) {
            trailing = got != 0 || std::ferror(f);
            break;
        }
        ++total;
        rec->image[sizeof rec->image - 1] = 0;
        const auto it = by_name.find(rec->image);
        if (it == by_name.end()) { ++unknown; continue; }
        Count& k = per_image[rec->image];
        ++k.n;
        vu0aot::Core c{};
        vu0cap::from_regs(rec->pre, c);
        std::memcpy(data, rec->pre_data, sizeof data);
        if (!run(*it->second, c, data, rec->entry & 511u)) { ++refused; ++k.bad; ++bad; continue; }
        const std::string d = vu0cap::first_difference(rec->post, rec->post_data, c, data);
        if (!d.empty()) {
            ++k.bad;
            if (++bad <= 10) std::printf("vu0_replay: record %llu: image %s entry %u: differs first in %s\n",
                                         static_cast<unsigned long long>(total), rec->image, rec->entry & 511u, d.c_str());
        }
    }
    std::fclose(f);
    for (const auto& [name, k] : per_image)
        std::printf("vu0_replay: image %s: %llu launches, %llu differ\n", name.c_str(), static_cast<unsigned long long>(k.n),
                    static_cast<unsigned long long>(k.bad));
    std::printf("vu0_replay: %llu launches replayed (float %s): %llu differ, %llu refused, %llu of an image this build lacks%s\n",
                static_cast<unsigned long long>(total - unknown), float_path(), static_cast<unsigned long long>(bad),
                static_cast<unsigned long long>(refused), static_cast<unsigned long long>(unknown), trailing ? "; a truncated record or a read error at the end" : "");
    return (bad == 0 && unknown == 0 && total > 0 && !trailing) ? 0 : 1;
}
