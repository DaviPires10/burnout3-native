// customvanilla (1.4.1, include/b3live/extra_vehicles.h): the race's extra cars by their vehicle data, native_play ->
// the renderer ('HXV1'). The renderer draws such a car from its own file: a car mod or prototype made from its donor's
// file (the shared "Beta coupe type 1": CUPE/CAR1.BGV's size, byte-identical to 0xD30) has the donor's header, so the
// header match alone drew the disc's car in the race.
#include "test.h"

#include "b3live/extra_vehicles.h"

using b3live::ExtraVehicle;

TEST(round_trip) {
    const std::vector<ExtraVehicle> cars = {{0x00A61080u, "XCUSCAR1"}, {0x00A70000u, "XBETCAR12"}};
    const std::vector<std::uint8_t> b = b3live::extra_vehicles_record(cars, 7);
    CHECK(b.size() == 16 + 2 * 16);
    CHECK(b3live::extra_vehicles_get32(b.data()) == b3live::kHostExtraCarsMagic && b3live::extra_vehicles_get32(b.data() + 4) == 7);
    CHECK(b3live::extra_vehicles_decode(b.data(), b.size()) == cars);
}

TEST(none_and_other_records) {
    const std::vector<std::uint8_t> empty = b3live::extra_vehicles_record({}, 3);   // (after a race: no extra car races)
    CHECK(empty.size() == 16 && b3live::extra_vehicles_decode(empty.data(), empty.size()).empty());
    std::vector<std::uint8_t> other = b3live::extra_vehicles_record({{0x00A61080u, "XCUSCAR1"}}, 1);
    other[0] = 'Z';   // another record
    CHECK(b3live::extra_vehicles_decode(other.data(), other.size()).empty());
    CHECK(b3live::extra_vehicles_decode(nullptr, 64).empty());
}

TEST(short_record_and_unset_cars) {
    const std::vector<std::uint8_t> b = b3live::extra_vehicles_record({{0x00A61080u, "XCUSCAR1"}, {0x00B00000u, "XCUSCAR2"}}, 1);
    CHECK(b3live::extra_vehicles_decode(b.data(), 16 + 16).size() == 1);   // (only the bytes read)
    // a car whose vehicle data is not set yet (the race's first VBlank) is left out
    const std::vector<std::uint8_t> z = b3live::extra_vehicles_record({{0, "XCUSCAR1"}, {0x00A61080u, "XCUSCAR1"}}, 2);
    const std::vector<ExtraVehicle> d = b3live::extra_vehicles_decode(z.data(), z.size());
    CHECK(d.size() == 1 && d[0].data == 0x00A61080u);
}

TEST(caps) {
    std::vector<ExtraVehicle> many;
    for (std::uint32_t i = 0; i < 12; ++i) many.push_back({0x00A00000u + 0x1000u * i, "XCUSCAR" + std::to_string(i)});
    const std::vector<std::uint8_t> b = b3live::extra_vehicles_record(many, 1);
    CHECK(b.size() == b3live::kHostExtraCarsBytes);   // (the race's 8 cars at most)
    CHECK(b3live::extra_vehicles_decode(b.data(), b.size()).size() == b3live::kHostExtraCarsMax);
    const std::vector<std::uint8_t> l = b3live::extra_vehicles_record({{0x00A61080u, "XCUSCAR123456789"}}, 1);
    CHECK(b3live::extra_vehicles_decode(l.data(), l.size())[0].name == "XCUSCAR1234");   // (11 characters kept)
}

TEST_MAIN("extra vehicles record (customvanilla)")
