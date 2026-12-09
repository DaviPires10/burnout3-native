// test_lampdamage: HEADLIGHT DAMAGE's rule (gh37, src/b3replay/lampdamage.h): whole above the flicker threshold; flickering
// more as the health falls; one lamp out, then both; the same answer for the same time (a replay draws the same); the
// players' lamps apart
#include "test.h"
#include "lampdamage.h"

using namespace b3replay;

namespace {
// the share of 1/15 s steps over 60 s where a lamp is below 1
double dipped(float health, int player, bool right) {
    int n = 0, dips = 0;
    for (double t = 0; t < 60.0; t += kLampFlickerStep, ++n) {
        const LampGains g = lamp_damage(health, t + 0.01, player);
        if ((right ? g.right : g.left) < 1.0f) ++dips;
    }
    return double(dips) / n;
}
}  // namespace

TEST(whole_when_healthy) {
    for (float h : {1.0f, 0.9f, 0.75f})
        for (double t = 0; t < 10; t += 0.01) {
            const LampGains g = lamp_damage(h, t, 0);
            CHECK(g.left == 1.0f && g.right == 1.0f && g.both() == 1.0f && g.side() == 0.0f);
        }
    const LampGains n = lamp_damage(std::nanf(""), 1.0, 0);
    CHECK(n.left == 1.0f && n.right == 1.0f);
}

TEST(flicker_grows) {
    const double a = dipped(0.7f, 0, false), b = dipped(0.5f, 0, false);
    CHECK(a > 0.0 && a < 0.1 && b > a && b < 0.3);
    for (double t = 0; t < 20; t += 0.05) {
        const LampGains g = lamp_damage(0.6f, t, 0);
        CHECK(g.left >= 0.15f && g.left <= 1.0f && g.right >= 0.15f && g.right <= 1.0f);   // dips, never out
        const LampGains h = lamp_damage(0.6f, t, 0);
        CHECK(g.left == h.left && g.right == h.right);   // the same at the same time
    }
    int differ = 0;   // the two lamps and the two players flicker apart
    for (double t = 0; t < 60; t += kLampFlickerStep) {
        const LampGains p0 = lamp_damage(0.5f, t + 0.01, 0), p1 = lamp_damage(0.5f, t + 0.01, 1);
        if (p0.left != p0.right || p0.left != p1.left) ++differ;
    }
    CHECK(differ > 20);
}

TEST(one_then_both_out) {
    for (double t = 0; t < 30; t += 0.05) {
        const LampGains g = lamp_damage(0.3f, t, 0);
        CHECK(g.left == 0.0f && g.right >= 0.0f && g.right <= 1.0f && (g.right == 0.0f || g.side() == 1.0f));
        const LampGains w = lamp_damage(0.0f, t, 0);
        CHECK(w.left == 0.0f && w.right == 0.0f && w.both() == 0.0f && w.side() == 0.0f);
        const LampGains b = lamp_damage(0.1f, t, 0);
        CHECK(b.left == 0.0f && (b.right == 0.0f || b.right == 0.6f));
    }
    int n = 0, out = 0;
    for (double t = 0; t < 60.0; t += kLampFlickerStep, ++n) out += lamp_damage(0.1f, t + 0.01, 0).right == 0.0f;
    CHECK(double(out) / n > 0.8 && double(out) / n < 0.97);   // mostly out, a sputter now and then
    CHECK(dipped(0.3f, 0, true) > dipped(0.5f, 0, true));
}

TEST_MAIN("HEADLIGHT DAMAGE: the lamps by the car's health (lampdamage)")
