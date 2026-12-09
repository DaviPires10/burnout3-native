// fovtraffic (1.4.1, src/b3replay/chase_box.h): the chase camera's eye kept out of the driven vehicle's box (drawn only).
// Measured on US/C2_V2 (trafficseries): the motorhome (HEVYCAR34, the Delivery Truck's camera) had the eye 3 cm behind
// its rear face (its box z -5.97 .. 5.91, the eye z -6.00, 2.25 up); a race car's chase eye is ~3 m behind its box.
#include "test.h"

#include "chase_box.h"

#include <cmath>

namespace {
using b3replay::Vehicle;

Vehicle box_vehicle(float half_w, float lo_y, float hi_y, float lo_z, float hi_z) {
    Vehicle v;   // (the identity matrix at the origin: model space is world space)
    v.shadow.sup[0] = half_w, v.shadow.sup[1] = hi_y, v.shadow.sup[2] = hi_z;
    v.shadow.inf[0] = -half_w, v.shadow.inf[1] = lo_y, v.shadow.inf[2] = lo_z;
    return v;
}
bool near(float a, float b) { return std::fabs(a - b) < 1e-3f; }
}  // namespace

TEST(motorhome_eye_moved_out_of_its_rear) {
    const Vehicle m = box_vehicle(1.60f, -0.11f, 3.25f, -5.97f, 5.91f);
    const float eye[3] = {-0.11f, 2.25f, -6.00f}, at[3] = {0, 0, 1};
    float t = 0;
    CHECK(b3replay::box_entry(m, eye, at, t) && near(t, 0.03f));
    CHECK(near(b3replay::chase_eye_back(m, eye, at, 1.0f), 0.97f));   // to 1 m behind its rear face
}

TEST(race_car_eye_left_alone) {
    const Vehicle c = box_vehicle(1.02f, -0.15f, 1.12f, -2.09f, 2.06f);
    const float eye[3] = {0.0f, 1.52f, -5.10f};
    const float l = std::sqrt(1.0f + 0.2f * 0.2f);
    const float at[3] = {0.0f, -0.2f / l, 1.0f / l};   // looking down at it a little
    CHECK(b3replay::chase_eye_back(c, eye, at, 1.0f) == 0.0f);
}

TEST(inside_negative_and_misses) {
    const Vehicle m = box_vehicle(1.0f, 0.0f, 2.0f, -3.0f, 3.0f);
    const float inside[3] = {0, 1, -1}, at[3] = {0, 0, 1};
    float t = 0;
    CHECK(b3replay::box_entry(m, inside, at, t) && near(t, -2.0f));   // the rear face 2 m behind the eye
    CHECK(near(b3replay::chase_eye_back(m, inside, at, 1.0f), 3.0f));
    const float beside[3] = {5, 1, -6};
    CHECK(!b3replay::box_entry(m, beside, at, t));                    // the line passes it
    const float ahead[3] = {0, 1, 6};
    CHECK(!b3replay::box_entry(m, ahead, at, t));                     // it is behind the eye
    Vehicle none;                                                     // no box (a capture without it)
    CHECK(b3replay::chase_eye_back(none, inside, at, 1.0f) == 0.0f);
}

TEST(turned_and_moved_vehicle) {
    Vehicle m = box_vehicle(1.0f, 0.0f, 2.0f, -3.0f, 3.0f);
    m.main.r[0][0] = 0, m.main.r[0][2] = -1;   // turned 90 degrees about y: its z along world x
    m.main.r[2][0] = 1, m.main.r[2][2] = 0;
    m.main.r[3][0] = 10, m.main.r[3][2] = 20;
    const float eye[3] = {6.5f, 1.0f, 20.0f}, at[3] = {1, 0, 0};   // 0.5 m behind its rear (world x 7)
    float t = 0;
    CHECK(b3replay::box_entry(m, eye, at, t) && near(t, 0.5f));
    CHECK(near(b3replay::chase_eye_back(m, eye, at, 1.0f), 0.5f));
}

// tallcam: a borrowed chase camera's eye kept 0.40 m above the driven vehicle's box top (its roof objects too).
// Measured: the taxi (COMP/CAR15, box top 1.33 with its sign) eye 1.40; a big rig (top 3.13) eye 2.30; a race car's
// (top 1.12) eye 1.52: 0.40 above, never raised
TEST(roof_lift_taxi_rig_and_race_car) {
    const Vehicle taxi = box_vehicle(1.09f, -0.11f, 1.33f, -2.70f, 2.80f);
    const float te[3] = {0.0f, 1.40f, -4.95f};
    CHECK(near(b3replay::roof_lift(taxi, te, 0.40f), 0.33f));
    const Vehicle rig = box_vehicle(1.30f, -0.20f, 3.13f, -4.08f, 4.00f);
    const float re[3] = {0.0f, 2.30f, -7.90f};
    CHECK(near(b3replay::roof_lift(rig, re, 0.40f), 1.23f));
    const Vehicle car = box_vehicle(1.02f, -0.15f, 1.12f, -2.09f, 2.06f);
    const float ce[3] = {0.0f, 1.52f, -5.10f};
    CHECK(b3replay::roof_lift(car, ce, 0.40f) == 0.0f);
    Vehicle none;   // (no box: nothing)
    CHECK(b3replay::roof_lift(none, te, 0.40f) == 0.0f);
}

TEST(roof_lift_in_the_vehicles_own_up) {
    Vehicle m = box_vehicle(1.0f, 0.0f, 2.0f, -3.0f, 3.0f);
    m.main.r[3][1] = 5.0f;                                   // on a hill: 5 m up
    const float eye[3] = {0.0f, 6.5f, -6.0f};                // 1.5 m above its origin
    CHECK(near(b3replay::roof_lift(m, eye, 0.40f), 0.90f));  // (2.0 + 0.40 - 1.5)
}

TEST_MAIN("chase_box (fovtraffic)")
