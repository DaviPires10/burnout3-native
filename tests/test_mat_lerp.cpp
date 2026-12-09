// The renderer's matrix interpolation between ticks (src/b3replay/mat_lerp.h): a spinning wheel turns half way at
// t = 0.5 about its own axle; busfix: a mirrored wheel (the bus's, determinant -1) the same, still mirrored -- before,
// its basis went through a quaternion as if a rotation and the frames between ticks drew it sideways.
#include "test.h"

#include "mat_lerp.h"

#include <cmath>

namespace {

using b3replay::Mat34;

// a wheel spun by `deg` about its axle (row 0: x), at (1, 2, 3); mirrored: the axle row negated
Mat34 wheel(float deg, bool mirrored) {
    const float a = deg * 3.14159265f / 180.0f, c = std::cos(a), s = std::sin(a);
    Mat34 m{};
    const float r[4][3] = {{mirrored ? -1.0f : 1.0f, 0, 0}, {0, c, s}, {0, -s, c}, {1, 2, 3}};
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 3; ++j) m.r[i][j] = r[i][j];
    return m;
}
float worst(const Mat34& a, const Mat34& b) {
    float w = 0;
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 3; ++j) w = std::max(w, std::fabs(a.r[i][j] - b.r[i][j]));
    return w;
}

TEST(wheel_spins_half_way) {
    for (bool mirrored : {false, true}) {
        const Mat34 m = b3replay::mat_lerp(wheel(10, mirrored), wheel(50, mirrored), 0.5f);
        CHECK(worst(m, wheel(30, mirrored)) < 1e-4f);   // (mirrored before busfix: the axle about 90 degrees off)
        CHECK(worst(b3replay::mat_lerp(wheel(10, mirrored), wheel(50, mirrored), 0.0f), wheel(10, mirrored)) == 0.0f);
    }
}

TEST(mixed_handedness_takes_the_nearer_tick) {
    const Mat34 a = wheel(10, false), b = wheel(50, true);
    CHECK(worst(b3replay::mat_lerp(a, b, 0.3f), a) == 0.0f);
    CHECK(worst(b3replay::mat_lerp(a, b, 0.7f), b) == 0.0f);
}

}  // namespace

TEST_MAIN("matrix interpolation (mat_lerp.h, busfix)")
