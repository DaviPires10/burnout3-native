// issue #23 (src/b3replay/trail_blend.h): between two ticks a skid mark's newest end moves with the interpolated car
// (CB3TrailEmitter::AddTrailSegment 0x2BCF60 moves that point to the wheel's new contact or appends one), so the mark
// stays under the wheel; any other change between the ticks keeps the tick's own list.
#include "test.h"

#include "trail_blend.h"

#include <cmath>

namespace {

using namespace b3replay;

TrailEmitter emitter(int count, float x0) {
    TrailEmitter e;
    e.id = 0x1db2b20;
    e.type = 1;
    e.count = count;
    for (int k = 0; k < count; ++k) {
        e.pt[k][0] = x0 + float(k);
        e.pt[k][1] = 0.5f;
        e.pt[k][2] = 2.0f * float(k);
        e.pt[k][3] = 10.0f + float(k) / 60.0f;   // the time each point was set
        e.dir[k][0] = 127;
    }
    return e;
}

bool near(float a, float b) { return std::fabs(a - b) < 1e-5f; }

}  // namespace

TEST(newest_point_moved) {
    const TrailEmitter a = emitter(3, 0);
    TrailEmitter b = a;
    b.pt[2][0] = 4.0f;   // the wheel went on: the newest point moved from x 2 to 4
    b.pt[2][3] = a.pt[2][3] + 1.0f / 60.0f;
    b.dir[2][0] = 90;
    const auto m = trail_between(a, b, 0.25f);
    CHECK(m != nullptr);
    CHECK(m->count == 3);
    CHECK(near(m->pt[2][0], 2.5f));
    CHECK(near(m->pt[2][3], a.pt[2][3] + 0.25f / 60.0f));
    CHECK(m->dir[2][0] == 90);
    CHECK(std::memcmp(m->pt, a.pt, sizeof m->pt[0] * 2) == 0);   // the older points as they were
    const auto full = trail_between(a, b, 1.0f);
    CHECK(near(full->pt[2][0], 4.0f));
}

TEST(point_appended) {
    const TrailEmitter a = emitter(3, 0);
    const TrailEmitter b = emitter(4, 0);   // a new point (x 3) after a's three
    const auto m = trail_between(a, b, 0.5f);
    CHECK(m != nullptr);
    CHECK(m->count == 4);
    CHECK(near(m->pt[3][0], 2.5f));   // from a's newest (x 2) half way to the new point
    CHECK(near(m->pt[3][2], 5.0f));
    CHECK(std::memcmp(m->pt, a.pt, sizeof m->pt[0] * 3) == 0);
}

TEST(second_point_sets_first_side) {
    TrailEmitter a = emitter(1, 0);
    TrailEmitter b = emitter(2, 0);
    b.dir[0][0] = -127;
    const auto m = trail_between(a, b, 0.5f);
    CHECK(m != nullptr);
    CHECK(m->count == 2);
    CHECK(m->dir[0][0] == -127);
}

TEST(other_changes_kept) {
    const TrailEmitter a = emitter(3, 0);
    CHECK(trail_between(a, emitter(3, 5), 0.5f) == nullptr);   // an older point differs: a trail started over
    CHECK(trail_between(a, emitter(2, 0), 0.5f) == nullptr);   // fewer points
    CHECK(trail_between(a, emitter(5, 0), 0.5f) == nullptr);   // more than one appended
    TrailEmitter other = emitter(4, 0);
    other.type = 2;
    CHECK(trail_between(a, other, 0.5f) == nullptr);           // another type
    CHECK(trail_between(emitter(16, 0), emitter(16, 1), 0.5f) == nullptr);
}

TEST(blend_lists) {
    auto a = std::make_shared<const TrailEmitter>(emitter(3, 0));
    TrailEmitter bm = *a;
    bm.pt[2][0] = 4.0f;
    auto b = std::make_shared<const TrailEmitter>(bm);
    TrailEmitter lone = emitter(2, 9);
    lone.id = 0x1db2a94;
    auto c = std::make_shared<const TrailEmitter>(lone);

    std::vector<std::shared_ptr<const TrailEmitter>> base{a, c};   // the usual frame: tick i towards tick i + 1
    blend_trails(base, {b}, 0.5f, true);
    CHECK(near(base[0]->pt[2][0], 3.0f));
    CHECK(base[1] == c);   // no match in the next tick: as it is

    std::vector<std::shared_ptr<const TrailEmitter>> newest{b};   // low latency: the newest tick, extrapolated from the one before
    blend_trails(newest, {a}, 1.25f, false);
    CHECK(near(newest[0]->pt[2][0], 4.5f));

    std::vector<std::shared_ptr<const TrailEmitter>> same{a};      // unchanged between the ticks: the same object kept
    blend_trails(same, {a}, 0.5f, true);
    CHECK(same[0] == a);
}
TEST_MAIN("trail_blend")
