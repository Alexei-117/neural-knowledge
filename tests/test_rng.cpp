#include "rng.hpp"

#include <catch2/catch_test_macros.hpp>

using namespace nk;

TEST_CASE("Same seed -> same sequence", "[rng]") {
    Rng a(42);
    Rng b(42);
    for (int i = 0; i < 32; ++i) {
        REQUIRE(a.next() == b.next());
    }
}

TEST_CASE("Different seeds -> different sequences", "[rng]") {
    Rng a(1);
    Rng b(2);
    bool any_diff = false;
    for (int i = 0; i < 32; ++i) {
        if (a.next() != b.next()) {
            any_diff = true;
            break;
        }
    }
    REQUIRE(any_diff);
}

TEST_CASE("Uniform float in [0, 1)", "[rng]") {
    Rng r(99);
    for (int i = 0; i < 10000; ++i) {
        const float v = r.uniform();
        REQUIRE(v >= 0.0f);
        REQUIRE(v < 1.0f);
    }
}

TEST_CASE("Range covers expected interval", "[rng]") {
    Rng r(7);
    bool hit_low = false, hit_high = false;
    for (int i = 0; i < 5000; ++i) {
        const std::uint32_t v = r.range(10, 20);
        REQUIRE(v >= 10);
        REQUIRE(v < 20);
        if (v == 10) hit_low = true;
        if (v == 19) hit_high = true;
    }
    REQUIRE(hit_low);
    REQUIRE(hit_high);
}

TEST_CASE("Split produces independent streams", "[rng]") {
    Rng base(123);
    Rng a = base.split(1, 0);
    Rng b = base.split(2, 0);
    bool any_diff = false;
    for (int i = 0; i < 32; ++i) {
        if (a.next() != b.next()) { any_diff = true; break; }
    }
    REQUIRE(any_diff);
}
