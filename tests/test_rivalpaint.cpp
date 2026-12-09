// test_rivalpaint: RIVAL PAINT (gh35, src/b3replay/rivalpaint.h): the schemes are distinct and well formed; a race's cars
// (the world's race car slots 0..7) get distinct schemes, the same for the same route every time; other routes shuffle
// them; a car outside the array still gets one
#include "test.h"
#include "rivalpaint.h"

#include <set>
#include <string>

using namespace b3replay;

TEST(schemes_well_formed) {
    std::set<std::uint32_t> bodies;
    for (const RivalScheme& s : kRivalSchemes) {
        CHECK(s.name && *s.name);
        CHECK(s.body <= 0xFFFFFFu && s.decals <= 0xFFFFFFu && s.wheels <= 0xFFFFFF && s.wheels >= -1);
        CHECK(s.finish >= 0 && s.finish <= 2);
        CHECK(s.body != s.decals);   // (the logos show on the body)
        bodies.insert(s.body);
    }
    CHECK(bodies.size() == kRivalSchemes.size());
}

TEST(slots) {
    CHECK(rival_slot(kRivalCars) == 0 && rival_slot(kRivalCars + kRivalCarStride) == 1);
    CHECK(rival_slot(0x00652350u) == 2 && rival_slot(0x006547B0u) == 3 && rival_slot(0x0065B4D0u) == 6);   // (a race's AI cars, as logged)
    CHECK(rival_slot(kRivalAiCars + 6 * kRivalAiStride) == 8 && rival_slot(kRivalAiCars + 7 * kRivalAiStride) == -1);
    CHECK(rival_slot(kRivalCars + 4) == -1 && rival_slot(0x100000) == -1);
}

TEST(distinct_and_stable) {
    int differ = 0;
    std::string prev;
    for (const char* route : {"TRACKS/US/C2_V2", "TRACKS/US/C3_V1", "TRACKS/EU/C1_V1", "TRACKS/AS/C2_V2", "", "x"}) {
        std::set<std::size_t> got;
        std::string order;
        for (std::uint32_t k = 0; k < 9; ++k) {   // the two players' and seven AI cars
            const std::uint32_t id = k < 2 ? kRivalCars + k * kRivalCarStride : kRivalAiCars + (k - 2) * kRivalAiStride;
            const std::size_t s = rival_scheme(route, id);
            CHECK(s < kRivalSchemes.size());
            CHECK(s == rival_scheme(route, id));   // the same every time
            got.insert(s);
            order += char('a' + s);
        }
        CHECK(got.size() == 9);   // no two cars of a race alike
        if (!prev.empty() && order != prev) ++differ;
        prev = order;
    }
    CHECK(differ >= 4);   // the tracks shuffle them
    CHECK(rival_scheme("TRACKS/US/C2_V2", 0x00700010u) < kRivalSchemes.size());   // (a network car: by its address)
}

TEST_MAIN("RIVAL PAINT: the schemes, a race's cars each their own, the same on a track every time (rivalpaint)")
