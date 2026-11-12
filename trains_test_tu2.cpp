/**
 * Second translation unit for trains_test.cpp.
 *
 * Including trains.h here checks that the header can be used in many
 * translation units (no multiple-definition link errors) and lets the main
 * test verify that global constants, counters and the main depot are single
 * objects across the whole program.
 */

#include "trains.h"

#include <cstddef>

// The constants are usable in constant expressions in every TU.
static_assert(STANDARD_FIRST_CLASS.seats() == 54);
static_assert(STANDARD_DINING == WagonType::DINING);

WagonSeries const* tu2_standard_address(WagonType type) {
    switch (type) {
        case WagonType::FIRST_CLASS: return &STANDARD_FIRST_CLASS;
        case WagonType::SECOND_CLASS: return &STANDARD_SECOND_CLASS;
        case WagonType::SLEEPER: return &STANDARD_SLEEPER;
        case WagonType::DINING: return &STANDARD_DINING;
    }
    return nullptr;
}

std::size_t tu2_ever_built() { return Wagon::ever_built(); }

std::size_t tu2_in_service() { return Wagon::in_service(); }

Wagon tu2_make_wagon(WagonSeries series) { return Wagon{series}; }

Depot& tu2_main_depot() { return main_depot(); }
