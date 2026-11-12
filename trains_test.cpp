/**
 * Comprehensive tests for task 3 "Pociągi" (trains.h).
 *
 * Build together with trains_test_tu2.cpp (second translation unit), e.g.:
 *   g++ -Wall -Wextra -O2 -std=c++23 -I<dir with trains.h> \
 *       trains_test.cpp trains_test_tu2.cpp -o trains_test
 *
 * The file has two parts:
 *   1. Compile-time checks (static_assert) of the interface: what must
 *      compile and – just as important – what must NOT compile.
 *   2. Runtime checks of behaviour. They don't abort on the first failure;
 *      every failure is reported with its line number and a summary is
 *      printed at the end (exit code 1 if anything failed).
 *
 * Wagon counters are global, so runtime tests compare counters before and
 * after (deltas), not absolute values. The order of tests in main() matters
 * only in two places: test_initial_state() must run first and
 * test_main_depot() must be the first code calling main_depot().
 */

#include "trains.h"

#include <compare>
#include <concepts>
#include <cstddef>
#include <initializer_list>
#include <iostream>
#include <sstream>
#include <string>
#include <type_traits>
#include <utility>

// ===========================================================================
// Mini test framework
// ===========================================================================

namespace test {
    int checks = 0;
    int failures = 0;
    char const* current = "";

    template <typename T>
    std::string show(T const& value) {
        if constexpr (requires(std::ostream& os) { os << value; }) {
            std::ostringstream os;
            os << value;
            std::string raw = os.str(), out;
            for (char c : raw) {
                if (c == '\n') out += "\\n";
                else if (c == '\t') out += "\\t";
                else out += c;
            }
            return out;
        } else {
            return "<unprintable>";
        }
    }

    void fail_header(char const* file, int line) {
        ++failures;
        std::cout << "  FAIL [" << current << "] " << file << ':' << line << '\n';
    }

    void check(bool ok, char const* expr, char const* file, int line) {
        ++checks;
        if (!ok) {
            fail_header(file, line);
            std::cout << "       " << expr << '\n';
        }
    }

    template <typename A, typename B>
    void check_eq(A const& a, B const& b, char const* ea, char const* eb,
                  char const* file, int line) {
        ++checks;
        bool ok;
        constexpr bool ints = std::is_integral_v<A> && std::is_integral_v<B> &&
                              !std::is_same_v<A, bool> && !std::is_same_v<B, bool>;
        if constexpr (ints) ok = std::cmp_equal(a, b);
        else ok = (a == b);
        if (!ok) {
            fail_header(file, line);
            std::cout << "       " << ea << " == " << eb << '\n'
                      << "       actual:   \"" << show(a) << "\"\n"
                      << "       expected: \"" << show(b) << "\"\n";
        }
    }

    template <typename T>
    std::string str(T const& value) {
        std::ostringstream os;
        os << value;
        return os.str();
    }

    // Returns its argument; used to hide self-assignment from the compiler
    // (avoids -Wself-move / -Wself-assign warnings).
    template <typename T>
    T& same(T& x) { return x; }

    // Snapshot of the wagon counters.
    struct Snapshot {
        std::size_t built = Wagon::ever_built();
        std::size_t alive = Wagon::in_service();
        long long built_delta() const {
            return static_cast<long long>(Wagon::ever_built()) - static_cast<long long>(built);
        }
        long long alive_delta() const {
            return static_cast<long long>(Wagon::in_service()) - static_cast<long long>(alive);
        }
    };
} // namespace test

#define CHECK(cond) test::check(static_cast<bool>(cond), #cond, __FILE__, __LINE__)
#define CHECK_EQ(a, b) test::check_eq((a), (b), #a, #b, __FILE__, __LINE__)
#define TEST(name) test::current = name

using test::Snapshot;
using test::str;

// Functions defined in trains_test_tu2.cpp (a second translation unit).
WagonSeries const* tu2_standard_address(WagonType type);
std::size_t tu2_ever_built();
std::size_t tu2_in_service();
Wagon tu2_make_wagon(WagonSeries series);
Depot& tu2_main_depot();

// ===========================================================================
// Part 1: compile-time checks
// ===========================================================================

namespace traits {
    // Copy-list-initialisation (T x = {args...}) – fails for explicit ctors.
    template <typename T>
    void accept(T);

    template <typename T, typename... Args>
    concept copy_list_initializable =
        requires(Args&&... args) { accept<T>({std::forward<Args>(args)...}); };

    template <typename T>
    concept has_less = requires(T const& a, T const& b) { a < b; };
    template <typename T>
    concept has_less_equal = requires(T const& a, T const& b) { a <= b; };
    template <typename T>
    concept has_greater = requires(T const& a, T const& b) { a > b; };
    template <typename T>
    concept has_greater_equal = requires(T const& a, T const& b) { a >= b; };

    template <typename D, typename A>
    concept can_add = requires(D& d, A&& a) { d += std::forward<A>(a); };

    template <typename D, typename A>
    concept add_returns_self = requires(D& d, A&& a) {
        { d += std::forward<A>(a) } -> std::same_as<D&>;
    };

    template <typename T>
    concept streamable = requires(std::ostream& os, T const& x) {
        { os << x } -> std::same_as<std::ostream&>;
    };

    template <typename T>
    using value_t = std::remove_cvref_t<T>;

    // Sanity checks of the helpers themselves, so that the negative checks
    // below cannot pass "by accident".
    struct Implicit2 { Implicit2(int, int) {} };
    struct Explicit2 { explicit Explicit2(int, int) {} };
    static_assert(copy_list_initializable<Implicit2, int, int>);
    static_assert(!copy_list_initializable<Explicit2, int, int>);
    static_assert(has_less<int> && !has_less<Explicit2>);
    static_assert(can_add<int, int> && !can_add<Explicit2, int>);
} // namespace traits

using namespace traits;

// --- WagonType -------------------------------------------------------------
static_assert(std::is_enum_v<WagonType>);
static_assert(!std::is_convertible_v<WagonType, int>, "WagonType -> int must not be implicit");
static_assert(!std::is_convertible_v<WagonType, std::size_t>);
static_assert(!std::is_convertible_v<int, WagonType>, "int -> WagonType must not be implicit");
static_assert(WagonType::FIRST_CLASS != WagonType::SECOND_CLASS);
static_assert(WagonType::SLEEPER != WagonType::DINING);
static_assert(WagonType::FIRST_CLASS != WagonType::DINING);

// --- WagonSeries -----------------------------------------------------------
static_assert(!std::is_default_constructible_v<WagonSeries>, "series needs parameters");
static_assert(std::is_constructible_v<WagonSeries, WagonType, std::size_t>);
static_assert(!copy_list_initializable<WagonSeries, WagonType, std::size_t>,
              "two-argument constructor must be explicit");
static_assert(std::is_convertible_v<WagonType, WagonSeries>,
              "WagonType -> WagonSeries must be implicit");
static_assert(std::is_copy_constructible_v<WagonSeries>);
static_assert(std::is_move_constructible_v<WagonSeries>);
static_assert(std::is_copy_assignable_v<WagonSeries>);
static_assert(std::is_move_assignable_v<WagonSeries>);
static_assert(!std::is_constructible_v<WagonSeries, int>);
static_assert(!std::is_constructible_v<WagonSeries, std::size_t>);
static_assert(!std::is_constructible_v<WagonSeries, std::size_t, WagonType>);
static_assert(std::equality_comparable<WagonSeries>);
static_assert(!has_less<WagonSeries>, "operator< must not be available for series");
static_assert(!has_less_equal<WagonSeries>, "operator<= must not be available for series");
static_assert(!has_greater<WagonSeries>, "operator> must not be available for series");
static_assert(!has_greater_equal<WagonSeries>, "operator>= must not be available for series");
static_assert(streamable<WagonSeries>);
static_assert(std::same_as<value_t<decltype(std::declval<WagonSeries const&>().seats())>, std::size_t>);
static_assert(std::same_as<value_t<decltype(std::declval<WagonSeries const&>().type())>, WagonType>);
static_assert(std::is_same_v<decltype(std::declval<WagonSeries&>() = std::declval<WagonSeries const&>()), WagonSeries&>);
static_assert(std::is_same_v<decltype(std::declval<WagonSeries&>() = std::declval<WagonSeries&&>()), WagonSeries&>);

// constexpr usage
namespace constexpr_checks {
    constexpr WagonSeries compact{WagonType::SECOND_CLASS, 60};
    static_assert(compact.seats() == 60);
    static_assert(compact.type() == WagonType::SECOND_CLASS);
    static_assert(compact != STANDARD_SECOND_CLASS);
    static_assert(!(compact == STANDARD_SECOND_CLASS));

    constexpr WagonSeries implicit_sleeper = WagonType::SLEEPER;
    static_assert(implicit_sleeper == STANDARD_SLEEPER);

    static_assert(STANDARD_FIRST_CLASS.type() == WagonType::FIRST_CLASS);
    static_assert(STANDARD_FIRST_CLASS.seats() == 54);
    static_assert(STANDARD_SECOND_CLASS.type() == WagonType::SECOND_CLASS);
    static_assert(STANDARD_SECOND_CLASS.seats() == 80);
    static_assert(STANDARD_SLEEPER.type() == WagonType::SLEEPER);
    static_assert(STANDARD_SLEEPER.seats() == 30);
    static_assert(STANDARD_DINING.type() == WagonType::DINING);
    static_assert(STANDARD_DINING.seats() == 32);

    static_assert(WagonSeries{WagonType::FIRST_CLASS}.seats() == 54);
    static_assert(WagonSeries{WagonType::SECOND_CLASS}.seats() == 80);
    static_assert(WagonSeries{WagonType::SLEEPER}.seats() == 30);
    static_assert(WagonSeries{WagonType::DINING}.seats() == 32);

    // Equality: same type and same seats.
    static_assert(WagonSeries{WagonType::FIRST_CLASS, 54} == STANDARD_FIRST_CLASS);
    static_assert(WagonSeries{WagonType::FIRST_CLASS, 55} != STANDARD_FIRST_CLASS);
    static_assert(WagonSeries{WagonType::SLEEPER, 32} != STANDARD_DINING);   // same seats, other type
    static_assert(WagonSeries{WagonType::DINING, 32} == STANDARD_DINING);
    static_assert(STANDARD_FIRST_CLASS != STANDARD_SECOND_CLASS);
    static_assert(STANDARD_SLEEPER != STANDARD_DINING);

    // Comparing with WagonType through the implicit conversion.
    static_assert(STANDARD_DINING == WagonType::DINING);
    static_assert(WagonType::DINING == STANDARD_DINING);
    static_assert(WagonSeries{WagonType::DINING, 1} != WagonType::DINING);

    // Copy, move and assignment are usable in constant expressions.
    constexpr WagonSeries copied{compact};
    static_assert(copied == compact);
    constexpr WagonSeries moved = [] {
        WagonSeries src{WagonType::DINING, 7};
        WagonSeries dst{std::move(src)};
        return dst;
    }();
    static_assert(moved.seats() == 7);
    constexpr WagonSeries assigned = [] {
        WagonSeries s{WagonType::FIRST_CLASS, 1};
        s = STANDARD_SLEEPER;
        WagonSeries t = WagonType::DINING;
        s = std::move(t);
        return s;
    }();
    static_assert(assigned == STANDARD_DINING);

    // Global constants: const WagonSeries with static storage (address is a
    // constant expression), usable as template arguments etc.
    static_assert(std::is_same_v<decltype(STANDARD_FIRST_CLASS), WagonSeries const>);
    static_assert(std::is_same_v<decltype(STANDARD_SECOND_CLASS), WagonSeries const>);
    static_assert(std::is_same_v<decltype(STANDARD_SLEEPER), WagonSeries const>);
    static_assert(std::is_same_v<decltype(STANDARD_DINING), WagonSeries const>);
    constexpr WagonSeries const* first_class_address = &STANDARD_FIRST_CLASS;
    static_assert(first_class_address->seats() == 54);
    template <std::size_t N> struct Tag {};
    [[maybe_unused]] Tag<STANDARD_SLEEPER.seats()> tag;
} // namespace constexpr_checks

// --- Wagon -----------------------------------------------------------------
static_assert(std::is_same_v<Wagon::unique_id_t, std::size_t>);
static_assert(std::is_default_constructible_v<Wagon>);
static_assert(std::is_constructible_v<Wagon, WagonSeries>);
static_assert(std::is_constructible_v<Wagon, WagonType>);
static_assert(!std::is_convertible_v<WagonSeries, Wagon>, "Wagon(WagonSeries) must be explicit");
static_assert(!std::is_convertible_v<WagonType, Wagon>);
static_assert(!std::is_constructible_v<Wagon, std::size_t>);
static_assert(!std::is_constructible_v<Wagon, int>);
static_assert(std::is_copy_constructible_v<Wagon>);
static_assert(std::is_move_constructible_v<Wagon>);
static_assert(std::is_copy_assignable_v<Wagon>);
static_assert(std::is_move_assignable_v<Wagon>);
static_assert(std::is_same_v<decltype(std::declval<Wagon&>() = std::declval<Wagon const&>()), Wagon&>);
static_assert(std::is_same_v<decltype(std::declval<Wagon&>() = std::declval<Wagon&&>()), Wagon&>);
static_assert(std::is_convertible_v<Wagon, WagonSeries>, "Wagon -> WagonSeries must be implicit");
static_assert(std::is_convertible_v<Wagon const&, WagonSeries>);
static_assert(!std::is_convertible_v<Wagon, bool>, "operator bool must be explicit");
static_assert(std::is_constructible_v<bool, Wagon const&>);
static_assert(!std::is_convertible_v<Wagon, std::size_t>);
static_assert(std::equality_comparable<Wagon>);
static_assert(std::three_way_comparable<Wagon>);
static_assert(std::totally_ordered<Wagon>);
static_assert(streamable<Wagon>);
static_assert(std::same_as<value_t<decltype(std::declval<Wagon const&>().number())>, Wagon::unique_id_t>);
static_assert(std::same_as<value_t<decltype(std::declval<Wagon const&>().series())>, WagonSeries>);
static_assert(std::same_as<value_t<decltype(Wagon::in_service())>, std::size_t>);
static_assert(std::same_as<value_t<decltype(Wagon::ever_built())>, std::size_t>);

// --- Locomotive ------------------------------------------------------------
static_assert(std::is_default_constructible_v<Locomotive>);
static_assert(std::is_constructible_v<Locomotive, char const*, std::size_t>);
static_assert(std::is_constructible_v<Locomotive, char const (&)[9], std::size_t>);
static_assert(std::is_constructible_v<Locomotive, std::string const&, std::size_t>);
static_assert(std::is_constructible_v<Locomotive, std::string&&, std::size_t>);
static_assert(!copy_list_initializable<Locomotive, char const*, std::size_t>,
              "Locomotive(designation, max_wagons) must be explicit");
static_assert(!copy_list_initializable<Locomotive, std::string, std::size_t>,
              "Locomotive(designation, max_wagons) must be explicit");
static_assert(!std::is_copy_constructible_v<Locomotive>, "locomotives cannot be copied");
static_assert(!std::is_copy_assignable_v<Locomotive>, "locomotives cannot be copied");
static_assert(std::is_move_constructible_v<Locomotive>);
static_assert(std::is_move_assignable_v<Locomotive>);
static_assert(std::is_same_v<decltype(std::declval<Locomotive&>() = std::declval<Locomotive&&>()), Locomotive&>);
static_assert(!std::is_convertible_v<Locomotive, bool>, "operator bool must be explicit");
static_assert(std::is_constructible_v<bool, Locomotive const&>);
static_assert(streamable<Locomotive>);
static_assert(std::same_as<value_t<decltype(std::declval<Locomotive const&>().max_wagons())>, std::size_t>);
static_assert(std::equality_comparable_with<decltype(std::declval<Locomotive const&>().designation()), std::string>);

// --- Train -----------------------------------------------------------------
static_assert(std::is_default_constructible_v<Train>);
static_assert(std::is_constructible_v<Train, Locomotive&&>);
static_assert(std::is_constructible_v<Train, Locomotive&&, std::initializer_list<Wagon>>);
static_assert(!std::is_constructible_v<Train, Locomotive&>, "train takes the locomotive by moving it");
static_assert(!std::is_constructible_v<Train, Locomotive const&>);
static_assert(!std::is_convertible_v<Locomotive, Train>, "Train(Locomotive) must be explicit");
static_assert(!copy_list_initializable<Train, Locomotive, std::initializer_list<Wagon>>,
              "Train(Locomotive, list) must be explicit");
static_assert(!std::is_copy_constructible_v<Train>, "trains cannot be copied");
static_assert(!std::is_copy_assignable_v<Train>, "trains cannot be copied");
static_assert(std::is_move_constructible_v<Train>);
static_assert(std::is_move_assignable_v<Train>);
static_assert(std::is_same_v<decltype(std::declval<Train&>() = std::declval<Train&&>()), Train&>);
static_assert(add_returns_self<Train, Wagon&>);
static_assert(add_returns_self<Train, Wagon const&>);
static_assert(add_returns_self<Train, Wagon>);
static_assert(std::is_same_v<decltype(std::declval<Train const&>()[0]), Wagon const&>,
              "operator[] must give read-only access without copying");
static_assert(std::is_same_v<decltype(std::declval<Train&>()[0]), Wagon const&>,
              "operator[] must give read-only access without copying");
static_assert(std::is_same_v<decltype(std::declval<Train const&>().locomotive()), Locomotive const&>);
static_assert(std::is_same_v<decltype(std::declval<Train&>().locomotive()), Locomotive const&>);
static_assert(!std::is_convertible_v<Train, bool>, "operator bool must be explicit");
static_assert(std::is_constructible_v<bool, Train const&>);
static_assert(streamable<Train>);
static_assert(std::same_as<value_t<decltype(std::declval<Train const&>().size())>, std::size_t>);
static_assert(std::same_as<value_t<decltype(std::declval<Train const&>().capacity())>, std::size_t>);
static_assert(std::same_as<value_t<decltype(std::declval<Train const&>().seats())>, std::size_t>);

// --- Depot -----------------------------------------------------------------
static_assert(std::is_default_constructible_v<Depot>);
static_assert(!std::is_copy_constructible_v<Depot>, "depots cannot be copied");
static_assert(!std::is_copy_assignable_v<Depot>, "depots cannot be copied");
static_assert(add_returns_self<Depot, Wagon>);
static_assert(add_returns_self<Depot, Locomotive>);
static_assert(!can_add<Depot, Wagon&>, "depot += lvalue wagon must not compile");
static_assert(!can_add<Depot, Wagon const&>, "depot += const wagon must not compile");
static_assert(!can_add<Depot, Wagon const>, "depot += const rvalue wagon must not compile");
static_assert(!can_add<Depot, Locomotive&>);
static_assert(std::same_as<decltype(std::declval<Depot&>().release_locomotive()), Locomotive>);
static_assert(std::same_as<decltype(std::declval<Depot&>().release_wagon(STANDARD_DINING)), Wagon>);
static_assert(std::same_as<decltype(std::declval<Depot&>().release_wagon(WagonType::DINING)), Wagon>);
static_assert(std::same_as<value_t<decltype(std::declval<Depot const&>().locomotives())>, std::size_t>);
static_assert(std::same_as<value_t<decltype(std::declval<Depot const&>().wagons())>, std::size_t>);
static_assert(std::same_as<value_t<decltype(std::declval<Depot const&>().wagons(STANDARD_DINING))>, std::size_t>);
static_assert(std::same_as<value_t<decltype(std::declval<Depot const&>().wagons(WagonType::DINING))>, std::size_t>);
static_assert(std::same_as<decltype(main_depot()), Depot&>);

// --- Dispatcher ------------------------------------------------------------
static_assert(std::is_default_constructible_v<Dispatcher>);
static_assert(std::is_constructible_v<Dispatcher, Depot&>);
static_assert(!std::is_convertible_v<Depot&, Dispatcher>, "Dispatcher(Depot&) must be explicit");
static_assert(!std::is_constructible_v<Dispatcher, Depot&&>, "dispatcher must not serve a temporary");
static_assert(!std::is_constructible_v<Dispatcher, Depot>, "dispatcher must not serve a temporary");
static_assert(!std::is_constructible_v<Dispatcher, Depot const&>, "dispatcher modifies the depot");
static_assert(std::is_copy_constructible_v<Dispatcher>);
static_assert(!std::is_copy_assignable_v<Dispatcher>, "dispatchers cannot be assigned");
static_assert(!std::is_move_assignable_v<Dispatcher>, "dispatchers cannot be assigned");
static_assert(std::is_same_v<decltype(std::declval<Dispatcher const&>().yard()), Depot const&>);
static_assert(std::same_as<decltype(std::declval<Dispatcher&>().assemble(STANDARD_DINING, 1)), Train>);
static_assert(std::same_as<decltype(std::declval<Dispatcher&>().assemble(WagonType::DINING, 1)), Train>);

// ===========================================================================
// Part 2: runtime checks
// ===========================================================================

namespace {

void test_initial_state() {
    TEST("initial state");
    // No wagon may be built before main() – in particular the main depot must
    // not be created during static initialisation.
    CHECK_EQ(Wagon::ever_built(), 0u);
    CHECK_EQ(Wagon::in_service(), 0u);
}

void test_series_runtime() {
    TEST("WagonSeries runtime");
    WagonSeries s{WagonType::SLEEPER, 12};
    CHECK(s.type() == WagonType::SLEEPER);
    CHECK_EQ(s.seats(), 12u);

    WagonSeries t = WagonType::FIRST_CLASS;
    CHECK(t == STANDARD_FIRST_CLASS);
    t = s;
    CHECK(t == s);
    t = WagonType::DINING;  // implicit conversion in assignment
    CHECK(t == STANDARD_DINING);

    // Equality is reflexive / symmetric, != is its negation.
    CHECK(s == s);
    CHECK(!(s != s));
    CHECK(s != t && t != s);

    // Passing WagonType where WagonSeries is expected.
    auto seats_of = [](WagonSeries x) { return x.seats(); };
    CHECK_EQ(seats_of(WagonType::SECOND_CLASS), 80u);
}

void test_series_output() {
    TEST("WagonSeries output");
    CHECK_EQ(str(STANDARD_FIRST_CLASS), "[1 klasa, miejsca: 54]");
    CHECK_EQ(str(STANDARD_SECOND_CLASS), "[2 klasa, miejsca: 80]");
    CHECK_EQ(str(STANDARD_SLEEPER), "[sypialny, miejsca: 30]");
    CHECK_EQ(str(STANDARD_DINING), "[restauracyjny, miejsca: 32]");
    CHECK_EQ(str(WagonSeries{WagonType::SECOND_CLASS, 60}), "[2 klasa, miejsca: 60]");
    CHECK_EQ(str(WagonSeries{WagonType::DINING, 0}), "[restauracyjny, miejsca: 0]");

    std::ostringstream os;
    os << STANDARD_SLEEPER << '|' << STANDARD_DINING;  // chaining
    CHECK_EQ(os.str(), "[sypialny, miejsca: 30]|[restauracyjny, miejsca: 32]");
}

void test_wagon_construction() {
    TEST("Wagon construction / destruction");
    Snapshot s;
    {
        Wagon w{STANDARD_FIRST_CLASS};
        CHECK(static_cast<bool>(w));
        CHECK_EQ(w.number(), s.built + 1);
        CHECK(w.series() == STANDARD_FIRST_CLASS);
        CHECK_EQ(s.built_delta(), 1);
        CHECK_EQ(s.alive_delta(), 1);

        Wagon from_type{WagonType::DINING};
        CHECK_EQ(from_type.number(), s.built + 2);
        CHECK(from_type.series() == STANDARD_DINING);

        Wagon custom{WagonSeries{WagonType::SLEEPER, 20}};
        CHECK_EQ(custom.number(), s.built + 3);
        CHECK(custom.series() == WagonSeries(WagonType::SLEEPER, 20));
        CHECK(custom.series() != STANDARD_SLEEPER);
        CHECK_EQ(s.alive_delta(), 3);

        Wagon empty;
        CHECK(!empty);
        CHECK_EQ(empty.number(), 0u);
        CHECK_EQ(s.built_delta(), 3);
        CHECK_EQ(s.alive_delta(), 3);
    }
    CHECK_EQ(s.built_delta(), 3);
    CHECK_EQ(s.alive_delta(), 0);

    {
        // Numbers are never reused.
        Wagon w{STANDARD_SECOND_CLASS};
        CHECK_EQ(w.number(), s.built + 4);
    }
    {
        Wagon const c{STANDARD_SECOND_CLASS};
        CHECK_EQ(c.number(), s.built + 5);
        CHECK(c.series() == STANDARD_SECOND_CLASS);
        CHECK(static_cast<bool>(c));
    }
    CHECK_EQ(s.alive_delta(), 0);
}

void test_wagon_copy_constructor() {
    TEST("Wagon copy constructor");
    Snapshot s;
    Wagon original{WagonSeries{WagonType::DINING, 40}};
    Wagon copy{original};
    CHECK_EQ(copy.number(), s.built + 2);
    CHECK_EQ(original.number(), s.built + 1);
    CHECK(copy.series() == original.series());
    CHECK(static_cast<bool>(copy));
    CHECK_EQ(s.built_delta(), 2);
    CHECK_EQ(s.alive_delta(), 2);

    Wagon const& const_ref = original;
    Wagon copy_of_const = const_ref;
    CHECK_EQ(copy_of_const.number(), s.built + 3);

    // Copy of an empty object is empty and builds nothing.
    Wagon empty;
    Wagon empty_copy{empty};
    CHECK(!empty_copy);
    CHECK_EQ(empty_copy.number(), 0u);
    CHECK_EQ(s.built_delta(), 3);
    CHECK_EQ(s.alive_delta(), 3);
}

void test_wagon_move_constructor() {
    TEST("Wagon move constructor");
    Snapshot s;
    Wagon source{STANDARD_SLEEPER};
    Wagon moved{std::move(source)};
    CHECK_EQ(moved.number(), s.built + 1);
    CHECK(moved.series() == STANDARD_SLEEPER);
    CHECK(!source);
    CHECK_EQ(source.number(), 0u);
    CHECK_EQ(s.built_delta(), 1);
    CHECK_EQ(s.alive_delta(), 1);

    Wagon empty;
    Wagon moved_empty{std::move(empty)};
    CHECK(!moved_empty);
    CHECK(!empty);
    CHECK_EQ(s.built_delta(), 1);
    CHECK_EQ(s.alive_delta(), 1);

    // A moved-from wagon is fully usable.
    source = moved;
    CHECK(static_cast<bool>(source));
    CHECK_EQ(source.number(), s.built + 2);
}

void test_wagon_copy_assignment() {
    TEST("Wagon copy assignment");
    {
        // Both non-empty: rebuild, number kept, series copied.
        Snapshot s;
        Wagon a{STANDARD_SLEEPER};
        Wagon b{WagonSeries{WagonType::FIRST_CLASS, 10}};
        Wagon& r = (a = b);
        CHECK(&r == &a);
        CHECK_EQ(a.number(), s.built + 1);
        CHECK(a.series() == b.series());
        CHECK_EQ(b.number(), s.built + 2);
        CHECK_EQ(s.built_delta(), 2);
        CHECK_EQ(s.alive_delta(), 2);
    }
    {
        // a empty, b non-empty: a new wagon is built.
        Snapshot s;
        Wagon a;
        Wagon b{STANDARD_DINING};
        a = b;
        CHECK(static_cast<bool>(a));
        CHECK_EQ(a.number(), s.built + 2);
        CHECK(a.series() == STANDARD_DINING);
        CHECK_EQ(s.built_delta(), 2);
        CHECK_EQ(s.alive_delta(), 2);
    }
    {
        // b empty: the wagon represented by a ceases to exist.
        Snapshot s;
        Wagon a{STANDARD_DINING};
        Wagon b;
        a = b;
        CHECK(!a);
        CHECK_EQ(a.number(), 0u);
        CHECK_EQ(s.built_delta(), 1);
        CHECK_EQ(s.alive_delta(), 0);
    }
    {
        // Both empty: nothing happens.
        Snapshot s;
        Wagon a, b;
        a = b;
        CHECK(!a && !b);
        CHECK_EQ(s.built_delta(), 0);
        CHECK_EQ(s.alive_delta(), 0);
    }
    {
        // Self-assignment does not change anything.
        Snapshot s;
        Wagon a{STANDARD_FIRST_CLASS};
        a = test::same(a);
        CHECK_EQ(a.number(), s.built + 1);
        CHECK(a.series() == STANDARD_FIRST_CLASS);
        CHECK_EQ(s.built_delta(), 1);
        CHECK_EQ(s.alive_delta(), 1);

        Wagon e;
        e = test::same(e);
        CHECK(!e);
        CHECK_EQ(s.built_delta(), 1);
    }
    {
        // Assigning the same series again keeps the number, builds nothing.
        Snapshot s;
        Wagon a{STANDARD_FIRST_CLASS}, b{STANDARD_FIRST_CLASS};
        a = b;
        a = b;
        CHECK_EQ(a.number(), s.built + 1);
        CHECK_EQ(s.built_delta(), 2);
    }
    {
        // Chained assignment.
        Snapshot s;
        Wagon a, b, c{STANDARD_SLEEPER};
        a = b = c;
        CHECK_EQ(b.number(), s.built + 2);
        CHECK_EQ(a.number(), s.built + 3);
        CHECK(a.series() == STANDARD_SLEEPER);
        CHECK_EQ(s.alive_delta(), 3);
    }
}

void test_wagon_move_assignment() {
    TEST("Wagon move assignment");
    {
        Snapshot s;
        Wagon a{STANDARD_FIRST_CLASS};
        Wagon b{STANDARD_DINING};
        Wagon& r = (a = std::move(b));
        CHECK(&r == &a);
        CHECK_EQ(a.number(), s.built + 2);
        CHECK(a.series() == STANDARD_DINING);
        CHECK(!b);
        CHECK_EQ(b.number(), 0u);
        CHECK_EQ(s.built_delta(), 2);
        CHECK_EQ(s.alive_delta(), 1);  // wagon nr built+1 ceased to exist
    }
    {
        // Into an empty object.
        Snapshot s;
        Wagon a;
        Wagon b{STANDARD_SLEEPER};
        a = std::move(b);
        CHECK_EQ(a.number(), s.built + 1);
        CHECK(!b);
        CHECK_EQ(s.alive_delta(), 1);
    }
    {
        // From an empty object: a's wagon ceases to exist.
        Snapshot s;
        Wagon a{STANDARD_SLEEPER};
        Wagon b;
        a = std::move(b);
        CHECK(!a);
        CHECK(!b);
        CHECK_EQ(s.alive_delta(), 0);
    }
    {
        // Self move-assignment does not change anything.
        Snapshot s;
        Wagon a{STANDARD_SECOND_CLASS};
        a = std::move(test::same(a));
        CHECK(static_cast<bool>(a));
        CHECK_EQ(a.number(), s.built + 1);
        CHECK(a.series() == STANDARD_SECOND_CLASS);
        CHECK_EQ(s.alive_delta(), 1);

        Wagon e;
        e = std::move(test::same(e));
        CHECK(!e);
        CHECK_EQ(s.alive_delta(), 1);
    }
    {
        // Assigning from a temporary.
        Snapshot s;
        Wagon a{STANDARD_FIRST_CLASS};
        a = Wagon{STANDARD_DINING};
        CHECK_EQ(a.number(), s.built + 2);
        CHECK(a.series() == STANDARD_DINING);
        CHECK_EQ(s.alive_delta(), 1);
    }
}

void test_wagon_comparison() {
    TEST("Wagon comparison");
    Wagon a{STANDARD_DINING};
    Wagon b{STANDARD_FIRST_CLASS};
    Wagon same_series{STANDARD_DINING};
    Wagon empty1, empty2;

    CHECK(a < b);
    CHECK(a <= b);
    CHECK(b > a);
    CHECK(b >= a);
    CHECK(a != b);
    CHECK(!(a == b));
    CHECK((a <=> b) < 0);
    CHECK((b <=> a) > 0);
    CHECK((a <=> a) == 0);
    CHECK(a == a);
    CHECK(a <= a && a >= a);

    // Same series does not make wagons equal – only numbers matter.
    CHECK(a != same_series);
    CHECK(a < same_series);

    // Empty objects have number 0.
    CHECK(empty1 == empty2);
    CHECK(empty1 < a);
    CHECK((empty1 <=> empty2) == 0);

    // A copy is a different wagon; a copy-assigned wagon keeps its number.
    Wagon copy{a};
    CHECK(copy != a);
    CHECK(a < copy);
    Wagon target{STANDARD_SLEEPER};
    std::size_t const n = target.number();
    target = a;
    CHECK_EQ(target.number(), n);
    CHECK(target != a);

    // A moved wagon is the same wagon.
    std::size_t const bn = b.number();
    Wagon moved{std::move(b)};
    CHECK_EQ(moved.number(), bn);
    CHECK(moved > a);
}

void test_wagon_conversions() {
    TEST("Wagon conversions");
    Wagon w{WagonSeries{WagonType::SECOND_CLASS, 42}};
    WagonSeries s = w;  // implicit
    CHECK(s == WagonSeries(WagonType::SECOND_CLASS, 42));
    auto seats_of = [](WagonSeries x) { return x.seats(); };
    CHECK_EQ(seats_of(w), 42u);

    Wagon const& cw = w;
    WagonSeries cs = cw;
    CHECK(cs == w.series());

    // Conversion does not build or copy any wagon.
    Snapshot snap;
    WagonSeries again = w;
    (void)again;
    CHECK_EQ(snap.built_delta(), 0);

    bool const nonempty = static_cast<bool>(w);
    CHECK(nonempty);
    Wagon e;
    CHECK(!static_cast<bool>(e));
    if (w) CHECK(true); else CHECK(false);
    if (e) CHECK(false);
}

void test_wagon_output() {
    TEST("Wagon output");
    Snapshot s;
    Wagon w{STANDARD_FIRST_CLASS};
    CHECK_EQ(str(w), "Wagon nr " + std::to_string(s.built + 1) + " [1 klasa, miejsca: 54]");
    Wagon custom{WagonSeries{WagonType::SECOND_CLASS, 60}};
    CHECK_EQ(str(custom), "Wagon nr " + std::to_string(s.built + 2) + " [2 klasa, miejsca: 60]");
    Wagon e;
    CHECK_EQ(str(e), "Wagon pusty");
    Wagon moved{std::move(w)};
    CHECK_EQ(str(w), "Wagon pusty");
    Wagon const& cref = moved;
    CHECK_EQ(str(cref), "Wagon nr " + std::to_string(s.built + 1) + " [1 klasa, miejsca: 54]");

    std::ostringstream os;
    os << e << '|' << e;
    CHECK_EQ(os.str(), "Wagon pusty|Wagon pusty");
}

void test_temporaries() {
    TEST("temporary objects");
    Snapshot s;
    // A temporary lives until the end of the full-expression.
    CHECK(Wagon{STANDARD_DINING}.number() == s.built + 1 &&
          Wagon::in_service() == s.alive + 1);
    CHECK_EQ(s.alive_delta(), 0);
    CHECK_EQ(s.built_delta(), 1);

    {
        // Binding to a const reference extends the lifetime.
        Wagon const& ref = Wagon{STANDARD_DINING};
        CHECK_EQ(ref.number(), s.built + 2);
        CHECK_EQ(s.alive_delta(), 1);
        Wagon&& rref = Wagon{STANDARD_SLEEPER};
        CHECK_EQ(rref.number(), s.built + 3);
        CHECK_EQ(s.alive_delta(), 2);
    }
    CHECK_EQ(s.alive_delta(), 0);

    // Guaranteed copy elision – returning a prvalue builds only one wagon.
    auto make = [] { return Wagon{STANDARD_FIRST_CLASS}; };
    Wagon made = make();
    CHECK_EQ(made.number(), s.built + 4);
    CHECK_EQ(s.built_delta(), 4);
}

void test_locomotive() {
    TEST("Locomotive");
    Locomotive eu07{"EU07-005", 3};
    CHECK(static_cast<bool>(eu07));
    CHECK(eu07.designation() == "EU07-005");
    CHECK_EQ(eu07.max_wagons(), 3u);

    std::string name = "SM42-100";
    Locomotive from_string{name, 1};
    CHECK(from_string.designation() == "SM42-100");
    CHECK_EQ(name, "SM42-100");  // the argument is copied, not modified
    name[0] = 'X';
    CHECK(from_string.designation() == "SM42-100");  // stores its own copy

    std::string const const_name = "ET22-001";
    Locomotive from_const{const_name, 5};
    CHECK(from_const.designation() == "ET22-001");

    char const* ptr = "EP09-020";
    Locomotive from_ptr{ptr, 12};
    CHECK(from_ptr.designation() == "EP09-020");
    CHECK_EQ(from_ptr.max_wagons(), 12u);

    Locomotive from_temp_string{std::string("ST44"), 7};
    CHECK(from_temp_string.designation() == "ST44");

    // Empty designation becomes "?".
    Locomotive unnamed{"", 2};
    CHECK(static_cast<bool>(unnamed));
    CHECK(unnamed.designation() == "?");
    CHECK_EQ(unnamed.max_wagons(), 2u);
    Locomotive unnamed2{std::string{}, 4};
    CHECK(unnamed2.designation() == "?");

    // A real locomotive with zero pulling power is still a locomotive.
    Locomotive weak{"WEAK", 0};
    CHECK(static_cast<bool>(weak));
    CHECK_EQ(weak.max_wagons(), 0u);

    // Empty object.
    Locomotive none;
    CHECK(!none);
    CHECK(none.designation() == "");
    CHECK_EQ(none.max_wagons(), 0u);

    // Locomotives don't touch wagon counters.
    Snapshot s;
    Locomotive extra{"X", 100};
    CHECK_EQ(s.built_delta(), 0);
}

void test_locomotive_move() {
    TEST("Locomotive move");
    Locomotive a{"EU07-005", 3};
    Locomotive b{std::move(a)};
    CHECK(static_cast<bool>(b));
    CHECK(b.designation() == "EU07-005");
    CHECK_EQ(b.max_wagons(), 3u);
    CHECK(!a);
    CHECK(a.designation() == "");
    CHECK_EQ(a.max_wagons(), 0u);

    Locomotive c{"SM42-100", 1};
    Locomotive& r = (c = std::move(b));
    CHECK(&r == &c);
    CHECK(c.designation() == "EU07-005");
    CHECK_EQ(c.max_wagons(), 3u);
    CHECK(!b);
    CHECK(b.designation() == "");
    CHECK_EQ(b.max_wagons(), 0u);

    // Moving an empty object empties the target.
    Locomotive d{"ET22", 6};
    Locomotive empty;
    d = std::move(empty);
    CHECK(!d);
    CHECK(d.designation() == "");
    CHECK_EQ(d.max_wagons(), 0u);

    // Assigning into an empty object.
    Locomotive e;
    e = Locomotive{"NEW", 9};
    CHECK(e.designation() == "NEW");
    CHECK_EQ(e.max_wagons(), 9u);

    // Self move-assignment does not change anything.
    c = std::move(test::same(c));
    CHECK(static_cast<bool>(c));
    CHECK(c.designation() == "EU07-005");
    CHECK_EQ(c.max_wagons(), 3u);

    Locomotive moved_empty{std::move(empty)};
    CHECK(!moved_empty);
}

void test_locomotive_output() {
    TEST("Locomotive output");
    CHECK_EQ(str(Locomotive{"EU07-005", 3}), "EU07-005 (uciąg: 3)");
    CHECK_EQ(str(Locomotive{"", 2}), "? (uciąg: 2)");
    CHECK_EQ(str(Locomotive{"Z", 0}), "Z (uciąg: 0)");
    CHECK_EQ(str(Locomotive{}), "brak lokomotywy");
    Locomotive a{"A", 1};
    Locomotive b{std::move(a)};
    CHECK_EQ(str(a), "brak lokomotywy");
    Locomotive const& cb = b;
    CHECK_EQ(str(cb), "A (uciąg: 1)");
}

void test_train_basic() {
    TEST("Train basic");
    Train empty;
    CHECK(!empty);
    CHECK_EQ(empty.size(), 0u);
    CHECK_EQ(empty.capacity(), 0u);
    CHECK_EQ(empty.seats(), 0u);
    CHECK(!empty.locomotive());

    Locomotive loco{"EU07-005", 3};
    Train t{std::move(loco)};
    CHECK(!loco);  // the locomotive was moved into the train
    CHECK(static_cast<bool>(t));
    CHECK(t.locomotive().designation() == "EU07-005");
    CHECK_EQ(t.locomotive().max_wagons(), 3u);
    CHECK_EQ(t.capacity(), 3u);
    CHECK_EQ(t.size(), 0u);
    CHECK_EQ(t.seats(), 0u);

    Train with_empty_list{Locomotive{"A", 2}, {}};
    CHECK_EQ(with_empty_list.size(), 0u);
    CHECK_EQ(with_empty_list.capacity(), 2u);

    // A train with an empty locomotive has no locomotive and capacity 0.
    Train no_loco{Locomotive{}};
    CHECK(!no_loco);
    CHECK_EQ(no_loco.capacity(), 0u);

    // Locomotive with zero pulling power: the train has a locomotive but no room.
    Train weak{Locomotive{"WEAK", 0}};
    CHECK(static_cast<bool>(weak));
    CHECK_EQ(weak.capacity(), 0u);
}

void test_train_initializer_list() {
    TEST("Train initializer list");
    {
        // L-values: the list holds copies, the train copies them again.
        Wagon a{STANDARD_FIRST_CLASS}, b{STANDARD_SECOND_CLASS};
        Snapshot s;
        Train t{Locomotive{"EU07-005", 3}, {a, b}};
        CHECK_EQ(t.size(), 2u);
        CHECK_EQ(t[0].number(), s.built + 3);
        CHECK_EQ(t[1].number(), s.built + 4);
        CHECK(t[0].series() == STANDARD_FIRST_CLASS);
        CHECK(t[1].series() == STANDARD_SECOND_CLASS);
        CHECK_EQ(s.built_delta(), 4);
        CHECK_EQ(s.alive_delta(), 2);  // list copies are gone
        CHECK(static_cast<bool>(a) && static_cast<bool>(b));
    }
    {
        // Wagons that don't fit are skipped and not copied.
        Wagon a{STANDARD_FIRST_CLASS}, b{STANDARD_SECOND_CLASS}, c{STANDARD_SLEEPER};
        Snapshot s;
        Train t{Locomotive{"SM42", 2}, {a, b, c}};
        CHECK_EQ(t.size(), 2u);
        CHECK_EQ(s.built_delta(), 3 + 2);
        CHECK_EQ(t[0].number(), s.built + 4);
        CHECK_EQ(t[1].number(), s.built + 5);
        CHECK(t[1].series() == STANDARD_SECOND_CLASS);
        CHECK_EQ(s.alive_delta(), 2);
    }
    {
        // Temporaries: built directly in the list, then copied by the train.
        Snapshot s;
        Train t{Locomotive{"SM42-100", 1}, {Wagon{STANDARD_SLEEPER}, Wagon{STANDARD_DINING}}};
        CHECK_EQ(t.size(), 1u);
        CHECK_EQ(t[0].number(), s.built + 3);
        CHECK(t[0].series() == STANDARD_SLEEPER);
        CHECK_EQ(s.built_delta(), 3);
        CHECK_EQ(s.alive_delta(), 1);
    }
    {
        // std::move into the list empties the source, the train still copies.
        Wagon third{STANDARD_DINING};
        Snapshot s;
        Train t{Locomotive{"SM42-101", 1}, {std::move(third)}};
        CHECK(!third);
        CHECK_EQ(t[0].number(), s.built + 1);
        CHECK_EQ(s.built_delta(), 1);
        CHECK_EQ(s.alive_delta(), 0);  // nr built: moved to list & destroyed, built+1 in train
    }
    {
        // Empty wagons are skipped and take no place.
        Wagon a{STANDARD_FIRST_CLASS}, empty, b{STANDARD_DINING};
        Snapshot s;
        Train t{Locomotive{"A", 2}, {empty, a, Wagon{}, b}};
        CHECK_EQ(t.size(), 2u);
        CHECK(t[0].series() == STANDARD_FIRST_CLASS);
        CHECK(t[1].series() == STANDARD_DINING);
        CHECK(static_cast<bool>(t[0]) && static_cast<bool>(t[1]));
        CHECK_EQ(s.built_delta(), 2 + 2);
    }
    {
        // Train without a locomotive copies nothing.
        Wagon a{STANDARD_FIRST_CLASS};
        Snapshot s;
        Train t{Locomotive{}, {a, a}};
        CHECK(!t);
        CHECK_EQ(t.size(), 0u);
        CHECK_EQ(s.built_delta(), 2);  // only the list copies
        CHECK_EQ(s.alive_delta(), 0);
    }
    {
        // Zero capacity locomotive copies nothing.
        Wagon a{STANDARD_FIRST_CLASS};
        Snapshot s;
        Train t{Locomotive{"ZERO", 0}, {a}};
        CHECK(static_cast<bool>(t));
        CHECK_EQ(t.size(), 0u);
        CHECK_EQ(s.built_delta(), 1);
    }
    {
        // The same wagon may be given many times – each copy is a new wagon.
        Wagon a{STANDARD_SLEEPER};
        Snapshot s;
        Train t{Locomotive{"A", 5}, {a, a, a}};
        CHECK_EQ(t.size(), 3u);
        CHECK(t[0] != t[1] && t[1] != t[2]);
        CHECK(t[0] < t[1] && t[1] < t[2]);
        CHECK_EQ(s.built_delta(), 6);
    }
}

void test_train_append() {
    TEST("Train +=");
    Train t{Locomotive{"EU07-005", 3}};
    Wagon first{STANDARD_FIRST_CLASS};
    Wagon second{STANDARD_SECOND_CLASS};

    {
        // L-value: a new wagon is built, the source is untouched.
        Snapshot s;
        Train& r = (t += first);
        CHECK(&r == &t);
        CHECK_EQ(t.size(), 1u);
        CHECK_EQ(t[0].number(), s.built + 1);
        CHECK(t[0].series() == STANDARD_FIRST_CLASS);
        CHECK(static_cast<bool>(first));
        CHECK_EQ(s.built_delta(), 1);
    }
    {
        // Const l-value: also copied.
        Wagon const& cref = second;
        Snapshot s;
        t += cref;
        CHECK_EQ(t.size(), 2u);
        CHECK_EQ(t[1].number(), s.built + 1);
        CHECK_EQ(s.built_delta(), 1);
    }
    {
        // R-value: the same wagon is moved in.
        Wagon dining{STANDARD_DINING};
        std::size_t const n = dining.number();
        Snapshot s;
        Train& r = (t += std::move(dining));
        CHECK(&r == &t);
        CHECK_EQ(t.size(), 3u);
        CHECK_EQ(t[2].number(), n);
        CHECK(!dining);
        CHECK_EQ(s.built_delta(), 0);
        CHECK_EQ(s.alive_delta(), 0);
    }
    {
        // Full train: nothing is built or moved.
        Snapshot s;
        t += first;
        CHECK_EQ(t.size(), 3u);
        CHECK_EQ(s.built_delta(), 0);
        t += std::move(second);
        CHECK_EQ(t.size(), 3u);
        CHECK(static_cast<bool>(second));
        CHECK_EQ(s.built_delta(), 0);
        CHECK_EQ(s.alive_delta(), 0);
        t += Wagon{STANDARD_SLEEPER};  // temporary: built by us, then destroyed
        CHECK_EQ(t.size(), 3u);
        CHECK_EQ(s.built_delta(), 1);
        CHECK_EQ(s.alive_delta(), 0);
    }
    {
        // Empty wagons are not attached.
        Train u{Locomotive{"A", 5}};
        Wagon empty;
        Snapshot s;
        u += empty;
        u += Wagon{};
        u += std::move(empty);
        CHECK_EQ(u.size(), 0u);
        CHECK_EQ(s.built_delta(), 0);
    }
    {
        // No locomotive: nothing can be attached.
        Train none;
        Wagon w{STANDARD_DINING};
        Snapshot s;
        none += w;
        none += std::move(w);
        CHECK_EQ(none.size(), 0u);
        CHECK(static_cast<bool>(w));
        CHECK_EQ(s.built_delta(), 0);
    }
    {
        // Chaining.
        Train u{Locomotive{"A", 3}};
        Wagon w{STANDARD_DINING};
        Snapshot s;
        (u += w) += Wagon{STANDARD_SLEEPER};
        CHECK_EQ(u.size(), 2u);
        CHECK(u[0].series() == STANDARD_DINING);
        CHECK(u[1].series() == STANDARD_SLEEPER);
        CHECK_EQ(s.built_delta(), 2);
    }
}

void test_train_access_and_seats() {
    TEST("Train [] / seats");
    Wagon a{STANDARD_FIRST_CLASS};
    std::size_t const an = a.number();
    Train t{Locomotive{"EU07-005", 4}};
    t += std::move(a);
    t += Wagon{STANDARD_SECOND_CLASS};
    t += Wagon{WagonSeries{WagonType::SLEEPER, 7}};
    Train const& ct = t;
    CHECK_EQ(ct.size(), 3u);
    CHECK_EQ(ct[0].number(), an);
    CHECK(ct[2].series() == WagonSeries(WagonType::SLEEPER, 7));
    CHECK_EQ(ct.seats(), 54u + 80u + 7u);
    CHECK_EQ(ct.capacity(), 4u);

    // operator[] gives a reference (no copy).
    Snapshot s;
    Wagon const& ref = t[1];
    CHECK(&ref == &t[1]);
    CHECK_EQ(s.built_delta(), 0);

    Train empty_seats{Locomotive{"A", 2}, {Wagon{WagonSeries{WagonType::DINING, 0}}}};
    CHECK_EQ(empty_seats.size(), 1u);
    CHECK_EQ(empty_seats.seats(), 0u);
}

void test_train_move() {
    TEST("Train move");
    {
        Train t{Locomotive{"EU07-005", 3}, {Wagon{STANDARD_FIRST_CLASS}, Wagon{STANDARD_DINING}}};
        std::size_t const n0 = t[0].number(), n1 = t[1].number();
        Snapshot s;
        Train moved{std::move(t)};
        CHECK(static_cast<bool>(moved));
        CHECK_EQ(moved.size(), 2u);
        CHECK_EQ(moved[0].number(), n0);
        CHECK_EQ(moved[1].number(), n1);
        CHECK(moved.locomotive().designation() == "EU07-005");
        CHECK(!t);
        CHECK_EQ(t.size(), 0u);
        CHECK_EQ(t.capacity(), 0u);
        CHECK_EQ(t.seats(), 0u);
        CHECK(!t.locomotive());
        CHECK_EQ(s.built_delta(), 0);
        CHECK_EQ(s.alive_delta(), 0);

        // The moved-from train is usable but has no locomotive.
        t += Wagon{STANDARD_DINING};
        CHECK_EQ(t.size(), 0u);
    }
    {
        Train a{Locomotive{"A", 2}, {Wagon{STANDARD_FIRST_CLASS}, Wagon{STANDARD_SLEEPER}}};
        Train b{Locomotive{"B", 5}, {Wagon{STANDARD_DINING}}};
        std::size_t const bn = b[0].number();
        Snapshot s;
        Train& r = (a = std::move(b));
        CHECK(&r == &a);
        CHECK(a.locomotive().designation() == "B");
        CHECK_EQ(a.capacity(), 5u);
        CHECK_EQ(a.size(), 1u);
        CHECK_EQ(a[0].number(), bn);
        CHECK(!b);
        CHECK_EQ(b.size(), 0u);
        CHECK_EQ(s.built_delta(), 0);
        CHECK_EQ(s.alive_delta(), -2);  // a's old wagons ceased to exist
    }
    {
        // Move-assign into an empty train and from an empty train.
        Train empty;
        Train full{Locomotive{"F", 1}, {Wagon{STANDARD_DINING}}};
        Snapshot s;
        empty = std::move(full);
        CHECK_EQ(empty.size(), 1u);
        CHECK(!full);
        CHECK_EQ(s.alive_delta(), 0);
        Train nothing;
        empty = std::move(nothing);
        CHECK(!empty);
        CHECK_EQ(empty.size(), 0u);
        CHECK_EQ(s.alive_delta(), -1);
    }
}

void test_train_lifetime() {
    TEST("Train lifetime");
    Snapshot s;
    {
        Train t{Locomotive{"A", 3}};
        t += Wagon{STANDARD_DINING};
        t += Wagon{STANDARD_SLEEPER};
        CHECK_EQ(s.alive_delta(), 2);
    }
    CHECK_EQ(s.alive_delta(), 0);
    CHECK_EQ(s.built_delta(), 2);

    // Returning a train by value doesn't copy wagons.
    auto make = [] {
        Train t{Locomotive{"R", 2}};
        t += Wagon{STANDARD_FIRST_CLASS};
        return t;
    };
    Train r = make();
    CHECK_EQ(r.size(), 1u);
    CHECK_EQ(s.built_delta(), 3);
    CHECK_EQ(s.alive_delta(), 1);
}

void test_train_no_copies_on_growth() {
    TEST("Train container doesn't copy wagons");
    constexpr std::size_t N = 1000;
    Train t{Locomotive{"BIG", N}};
    Snapshot s;
    for (std::size_t i = 0; i < N; ++i) t += Wagon{STANDARD_SECOND_CLASS};
    CHECK_EQ(t.size(), N);
    CHECK_EQ(s.built_delta(), static_cast<long long>(N));
    CHECK_EQ(s.alive_delta(), static_cast<long long>(N));
    bool numbers_ok = true;
    for (std::size_t i = 0; i < N; ++i) numbers_ok = numbers_ok && t[i].number() == s.built + i + 1;
    CHECK(numbers_ok);
    CHECK_EQ(t.seats(), N * 80);

    Train u{Locomotive{"BIG2", 500}};
    Wagon w{STANDARD_DINING};
    Snapshot s2;
    for (int i = 0; i < 600; ++i) u += w;
    CHECK_EQ(u.size(), 500u);
    CHECK_EQ(s2.built_delta(), 500);
    CHECK_EQ(u[499].number(), s2.built + 500);

    Snapshot s3;
    Train moved{std::move(t)};
    Train assigned;
    assigned = std::move(moved);
    CHECK_EQ(assigned.size(), N);
    CHECK_EQ(s3.built_delta(), 0);
}

void test_train_output() {
    TEST("Train output");
    CHECK_EQ(str(Train{}), "Skład: brak lokomotywy");
    CHECK_EQ(str(Train{Locomotive{"EU07-005", 3}}), "Skład: EU07-005 (uciąg: 3)");

    Snapshot s;
    Train t{Locomotive{"EU07-005", 3}};
    t += Wagon{STANDARD_FIRST_CLASS};
    t += Wagon{WagonSeries{WagonType::SECOND_CLASS, 60}};
    std::string const expected =
        "Skład: EU07-005 (uciąg: 3)\n"
        "\tWagon nr " + std::to_string(s.built + 1) + " [1 klasa, miejsca: 54]\n"
        "\tWagon nr " + std::to_string(s.built + 2) + " [2 klasa, miejsca: 60]";
    CHECK_EQ(str(t), expected);

    Train const& ct = t;
    std::ostringstream os;
    os << ct << '|' << Train{};
    CHECK_EQ(os.str(), expected + "|Skład: brak lokomotywy");

    Train moved{std::move(t)};
    CHECK_EQ(str(t), "Skład: brak lokomotywy");
}

void test_depot_basic() {
    TEST("Depot basic");
    Snapshot s;
    Depot d;
    CHECK_EQ(d.locomotives(), 0u);
    CHECK_EQ(d.wagons(), 0u);
    CHECK_EQ(d.wagons(STANDARD_DINING), 0u);
    Locomotive none = d.release_locomotive();
    CHECK(!none);
    Wagon w = d.release_wagon(STANDARD_DINING);
    CHECK(!w);
    CHECK_EQ(s.built_delta(), 0);

    // Accepting moves; numbers are preserved; returns *this.
    Wagon a{STANDARD_FIRST_CLASS};
    std::size_t const an = a.number();
    Snapshot s2;
    Depot& r = (d += std::move(a));
    CHECK(&r == &d);
    CHECK(!a);
    CHECK_EQ(d.wagons(), 1u);
    CHECK_EQ(s2.built_delta(), 0);
    CHECK_EQ(s2.alive_delta(), 0);

    Locomotive l{"EU07-001", 8};
    Depot& r2 = (d += std::move(l));
    CHECK(&r2 == &d);
    CHECK(!l);
    CHECK_EQ(d.locomotives(), 1u);

    // Empty objects are not accepted.
    d += Wagon{};
    d += Locomotive{};
    Wagon empty;
    d += std::move(empty);
    CHECK_EQ(d.wagons(), 1u);
    CHECK_EQ(d.locomotives(), 1u);

    // Chaining.
    (d += Wagon{STANDARD_DINING}) += Locomotive{"X", 1};
    CHECK_EQ(d.wagons(), 2u);
    CHECK_EQ(d.locomotives(), 2u);

    Wagon released = d.release_wagon(STANDARD_FIRST_CLASS);
    CHECK_EQ(released.number(), an);
    CHECK_EQ(d.wagons(), 1u);
}

void test_depot_release_order() {
    TEST("Depot release order");
    Depot d;
    d += Locomotive{"L1", 1};
    d += Locomotive{"L2", 2};
    d += Locomotive{"L3", 3};

    Snapshot s;
    d += Wagon{STANDARD_FIRST_CLASS};                        // +1
    d += Wagon{STANDARD_SECOND_CLASS};                       // +2
    d += Wagon{STANDARD_FIRST_CLASS};                        // +3
    d += Wagon{WagonSeries{WagonType::FIRST_CLASS, 60}};     // +4 (other series!)
    d += Wagon{STANDARD_SECOND_CLASS};                       // +5
    d += Wagon{STANDARD_FIRST_CLASS};                        // +6

    Depot const& cd = d;
    CHECK_EQ(cd.wagons(), 6u);
    CHECK_EQ(cd.wagons(STANDARD_FIRST_CLASS), 3u);
    CHECK_EQ(cd.wagons(WagonType::FIRST_CLASS), 3u);  // implicit conversion
    CHECK_EQ(cd.wagons(WagonSeries{WagonType::FIRST_CLASS, 60}), 1u);
    CHECK_EQ(cd.wagons(STANDARD_SECOND_CLASS), 2u);
    CHECK_EQ(cd.wagons(STANDARD_DINING), 0u);
    CHECK_EQ(cd.wagons(WagonSeries{WagonType::SLEEPER, 54}), 0u);  // same seats, other type
    CHECK_EQ(cd.locomotives(), 3u);

    // Wagons are released by moving, first of the series, keeping the order.
    Snapshot after_build;
    Wagon w = d.release_wagon(STANDARD_SECOND_CLASS);
    CHECK_EQ(w.number(), s.built + 2);
    CHECK(w.series() == STANDARD_SECOND_CLASS);
    w = d.release_wagon(STANDARD_FIRST_CLASS);
    CHECK_EQ(w.number(), s.built + 1);
    w = d.release_wagon(WagonType::FIRST_CLASS);
    CHECK_EQ(w.number(), s.built + 3);
    w = d.release_wagon(STANDARD_FIRST_CLASS);
    CHECK_EQ(w.number(), s.built + 6);
    w = d.release_wagon(STANDARD_FIRST_CLASS);
    CHECK(!w);
    w = d.release_wagon(WagonSeries{WagonType::FIRST_CLASS, 60});
    CHECK_EQ(w.number(), s.built + 4);
    CHECK_EQ(d.wagons(), 1u);
    CHECK_EQ(d.wagons(STANDARD_SECOND_CLASS), 1u);
    CHECK_EQ(after_build.built_delta(), 0);

    // Using a wagon as the series (implicit conversion).
    Wagon probe{STANDARD_SECOND_CLASS};
    CHECK_EQ(d.wagons(probe), 1u);
    Wagon last = d.release_wagon(probe);
    CHECK_EQ(last.number(), s.built + 5);
    CHECK_EQ(d.wagons(), 0u);

    // Locomotives: first in, first out; moved, not copied.
    Locomotive l = d.release_locomotive();
    CHECK(l.designation() == "L1");
    CHECK_EQ(l.max_wagons(), 1u);
    CHECK(d.release_locomotive().designation() == "L2");
    d += Locomotive{"L4", 4};
    CHECK(d.release_locomotive().designation() == "L3");
    CHECK(d.release_locomotive().designation() == "L4");
    CHECK(!d.release_locomotive());
    CHECK_EQ(d.locomotives(), 0u);
}

void test_depot_lifetime() {
    TEST("Depot lifetime");
    Snapshot s;
    {
        Depot d;
        d += Wagon{STANDARD_DINING};
        d += Wagon{STANDARD_SLEEPER};
        d += Wagon{STANDARD_SLEEPER};
        CHECK_EQ(s.alive_delta(), 3);
        Wagon out = d.release_wagon(STANDARD_SLEEPER);
        CHECK_EQ(s.alive_delta(), 3);
    }
    CHECK_EQ(s.alive_delta(), 0);
    CHECK_EQ(s.built_delta(), 3);

    // Many wagons – the depot must not copy them.
    constexpr std::size_t N = 1000;
    Depot big;
    Snapshot s2;
    for (std::size_t i = 0; i < N; ++i)
        big += Wagon{i % 2 ? STANDARD_FIRST_CLASS : STANDARD_SECOND_CLASS};
    CHECK_EQ(s2.built_delta(), static_cast<long long>(N));
    CHECK_EQ(big.wagons(), N);
    CHECK_EQ(big.wagons(STANDARD_FIRST_CLASS), N / 2);
    bool order_ok = true;
    for (std::size_t i = 0; i < N / 2; ++i) {
        Wagon w = big.release_wagon(STANDARD_FIRST_CLASS);
        order_ok = order_ok && w.number() == s2.built + 2 * i + 2;
    }
    CHECK(order_ok);
    CHECK_EQ(big.wagons(), N / 2);
    CHECK_EQ(s2.built_delta(), static_cast<long long>(N));
    CHECK_EQ(s2.alive_delta(), static_cast<long long>(N / 2));
}

void test_dispatcher_local() {
    TEST("Dispatcher (local depot)");
    Depot local;
    local += Locomotive{"SM42-100", 2};
    local += Locomotive{"EU07-005", 4};
    Snapshot s;
    local += Wagon{STANDARD_SLEEPER};     // +1
    local += Wagon{STANDARD_DINING};      // +2
    local += Wagon{STANDARD_SLEEPER};     // +3
    local += Wagon{STANDARD_SLEEPER};     // +4

    Dispatcher d{local};
    CHECK(&d.yard() == &local);
    Dispatcher const& cd = d;
    CHECK_EQ(cd.yard().wagons(), 4u);
    CHECK_EQ(cd.yard().locomotives(), 2u);

    // Copy serves the same depot.
    Dispatcher copy{d};
    CHECK(&copy.yard() == &local);

    Snapshot before;
    // Limited by capacity (2), wagons in order of arrival.
    Train t1 = d.assemble(STANDARD_SLEEPER, 5);
    CHECK(static_cast<bool>(t1));
    CHECK(t1.locomotive().designation() == "SM42-100");
    CHECK_EQ(t1.size(), 2u);
    CHECK_EQ(t1[0].number(), s.built + 1);
    CHECK_EQ(t1[1].number(), s.built + 3);
    CHECK_EQ(local.locomotives(), 1u);
    CHECK_EQ(local.wagons(), 2u);
    CHECK_EQ(local.wagons(STANDARD_SLEEPER), 1u);

    // Limited by available wagons; the copy works on the same depot.
    Train t2 = copy.assemble(WagonType::SLEEPER, 3);
    CHECK(t2.locomotive().designation() == "EU07-005");
    CHECK_EQ(t2.size(), 1u);
    CHECK_EQ(t2[0].number(), s.built + 4);
    CHECK_EQ(local.locomotives(), 0u);
    CHECK_EQ(local.wagons(), 1u);
    CHECK_EQ(before.built_delta(), 0);
    CHECK_EQ(before.alive_delta(), 0);

    // No locomotive: empty train, depot unchanged.
    Train t3 = d.assemble(STANDARD_DINING, 1);
    CHECK(!t3);
    CHECK_EQ(t3.size(), 0u);
    CHECK_EQ(local.wagons(), 1u);
    CHECK_EQ(local.wagons(STANDARD_DINING), 1u);

    // Limited by requested count.
    local += Locomotive{"BIG", 10};
    local += Wagon{STANDARD_DINING};
    local += Wagon{STANDARD_DINING};
    Train t4 = d.assemble(STANDARD_DINING, 2);
    CHECK_EQ(t4.size(), 2u);
    CHECK_EQ(t4[0].number(), s.built + 2);
    CHECK_EQ(t4.capacity(), 10u);
    CHECK_EQ(local.wagons(STANDARD_DINING), 1u);

    // Count 0: the locomotive is taken, no wagons.
    local += Locomotive{"ZERO-REQ", 3};
    Train t5 = d.assemble(STANDARD_DINING, 0);
    CHECK(static_cast<bool>(t5));
    CHECK_EQ(t5.size(), 0u);
    CHECK_EQ(local.locomotives(), 0u);
    CHECK_EQ(local.wagons(STANDARD_DINING), 1u);

    // No wagons of the series: the locomotive is still taken.
    local += Locomotive{"NO-WAGONS", 3};
    Train t6 = d.assemble(STANDARD_FIRST_CLASS, 3);
    CHECK(static_cast<bool>(t6));
    CHECK(t6.locomotive().designation() == "NO-WAGONS");
    CHECK_EQ(t6.size(), 0u);
    CHECK_EQ(local.locomotives(), 0u);

    // Zero-capacity locomotive.
    local += Locomotive{"WEAK", 0};
    Train t7 = d.assemble(STANDARD_DINING, 5);
    CHECK(static_cast<bool>(t7));
    CHECK_EQ(t7.size(), 0u);
    CHECK_EQ(local.wagons(STANDARD_DINING), 1u);

    // Only exactly matching series are taken (type AND seats).
    local += Locomotive{"EXACT", 5};
    local += Wagon{WagonSeries{WagonType::DINING, 10}};
    Train t8 = d.assemble(WagonSeries{WagonType::DINING, 10}, 5);
    CHECK_EQ(t8.size(), 1u);
    CHECK(t8[0].series() == WagonSeries(WagonType::DINING, 10));
    CHECK_EQ(local.wagons(STANDARD_DINING), 1u);

    // Assembled trains can be extended further.
    t8 += Wagon{STANDARD_DINING};
    CHECK_EQ(t8.size(), 2u);
}

void test_dispatcher_lifetime() {
    TEST("Dispatcher – trains own their wagons");
    Depot local;
    local += Locomotive{"L", 3};
    local += Wagon{STANDARD_SLEEPER};
    local += Wagon{STANDARD_SLEEPER};
    Snapshot s;
    {
        Train t = Dispatcher{local}.assemble(STANDARD_SLEEPER, 3);
        CHECK_EQ(t.size(), 2u);
        CHECK_EQ(s.alive_delta(), 0);
    }
    // Trains are not returned to the depot.
    CHECK_EQ(s.alive_delta(), -2);
    CHECK_EQ(local.wagons(), 0u);
    CHECK_EQ(local.locomotives(), 0u);
}

void test_main_depot() {
    TEST("main_depot");
    // Must be the FIRST call of main_depot() in the whole program.
    Snapshot s;
    Depot& central = main_depot();
    CHECK_EQ(s.built_delta(), 8);
    CHECK_EQ(s.alive_delta(), 8);
    CHECK(&main_depot() == &central);
    CHECK_EQ(s.built_delta(), 8);  // created only once

    CHECK_EQ(central.locomotives(), 2u);
    CHECK_EQ(central.wagons(), 8u);
    CHECK_EQ(central.wagons(STANDARD_FIRST_CLASS), 1u);
    CHECK_EQ(central.wagons(STANDARD_SECOND_CLASS), 4u);
    CHECK_EQ(central.wagons(STANDARD_SLEEPER), 2u);
    CHECK_EQ(central.wagons(STANDARD_DINING), 1u);

    Dispatcher dispatcher;
    CHECK(&dispatcher.yard() == &central);
    Dispatcher explicit_main{main_depot()};
    CHECK(&explicit_main.yard() == &central);
    Dispatcher copy{dispatcher};
    CHECK(&copy.yard() == &central);

    // Wagon numbers reveal the build order: 1st, 2nd x4, sleeper x2, dining.
    Snapshot before;
    Train sleepers = dispatcher.assemble(STANDARD_SLEEPER, 10);
    CHECK_EQ(str(sleepers.locomotive()), "EU07-001 (uciąg: 8)");
    CHECK_EQ(sleepers.capacity(), 8u);
    CHECK_EQ(sleepers.size(), 2u);
    CHECK_EQ(sleepers[0].number(), s.built + 6);
    CHECK_EQ(sleepers[1].number(), s.built + 7);

    Train first = copy.assemble(WagonType::FIRST_CLASS, 5);
    CHECK_EQ(str(first.locomotive()), "EP09-020 (uciąg: 12)");
    CHECK_EQ(first.size(), 1u);
    CHECK_EQ(first[0].number(), s.built + 1);

    // No more locomotives.
    Train nothing = dispatcher.assemble(STANDARD_SECOND_CLASS, 3);
    CHECK(!nothing);
    CHECK_EQ(central.wagons(STANDARD_SECOND_CLASS), 4u);

    central += Locomotive{"EXTRA", 3};
    Train second = dispatcher.assemble(STANDARD_SECOND_CLASS, 4);
    CHECK_EQ(second.size(), 3u);
    CHECK_EQ(second[0].number(), s.built + 2);
    CHECK_EQ(second[2].number(), s.built + 4);
    CHECK_EQ(central.wagons(), 2u);
    CHECK_EQ(central.wagons(STANDARD_SECOND_CLASS), 1u);
    CHECK_EQ(central.release_wagon(STANDARD_DINING).number(), s.built + 8);
    CHECK_EQ(central.release_wagon(STANDARD_SECOND_CLASS).number(), s.built + 5);
    CHECK_EQ(central.wagons(), 0u);
    CHECK_EQ(before.built_delta(), 0);
}

void test_multiple_translation_units() {
    TEST("multiple translation units");
    CHECK(tu2_standard_address(WagonType::FIRST_CLASS) == &STANDARD_FIRST_CLASS);
    CHECK(tu2_standard_address(WagonType::SECOND_CLASS) == &STANDARD_SECOND_CLASS);
    CHECK(tu2_standard_address(WagonType::SLEEPER) == &STANDARD_SLEEPER);
    CHECK(tu2_standard_address(WagonType::DINING) == &STANDARD_DINING);

    // Counters are shared between translation units.
    CHECK_EQ(tu2_ever_built(), Wagon::ever_built());
    CHECK_EQ(tu2_in_service(), Wagon::in_service());
    Snapshot s;
    Wagon w = tu2_make_wagon(STANDARD_DINING);
    CHECK_EQ(w.number(), s.built + 1);
    CHECK_EQ(s.built_delta(), 1);
    CHECK_EQ(s.alive_delta(), 1);
    CHECK_EQ(tu2_ever_built(), Wagon::ever_built());

    Wagon local{STANDARD_DINING};
    CHECK_EQ(local.number(), s.built + 2);
    CHECK_EQ(tu2_ever_built(), Wagon::ever_built());

    // The main depot is a single object.
    CHECK(&tu2_main_depot() == &main_depot());
    CHECK_EQ(s.built_delta(), 2);
}

void test_final_balance() {
    TEST("final balance");
    // Everything created in the tests above is gone except the main depot
    // (now empty after test_main_depot). Nothing should be leaking.
    CHECK_EQ(main_depot().wagons(), 0u);
    CHECK_EQ(Wagon::in_service(), 0u);
}

} // namespace

int main() {
    test_initial_state();
    test_series_runtime();
    test_series_output();
    test_wagon_construction();
    test_wagon_copy_constructor();
    test_wagon_move_constructor();
    test_wagon_copy_assignment();
    test_wagon_move_assignment();
    test_wagon_comparison();
    test_wagon_conversions();
    test_wagon_output();
    test_temporaries();
    test_locomotive();
    test_locomotive_move();
    test_locomotive_output();
    test_train_basic();
    test_train_initializer_list();
    test_train_append();
    test_train_access_and_seats();
    test_train_move();
    test_train_lifetime();
    test_train_no_copies_on_growth();
    test_train_output();
    test_depot_basic();
    test_depot_release_order();
    test_depot_lifetime();
    test_dispatcher_local();
    test_dispatcher_lifetime();
    test_main_depot();               // first call of main_depot()!
    test_multiple_translation_units();
    test_final_balance();

    std::cout << (test::failures == 0 ? "ALL PASSED" : "FAILED") << ": "
              << test::checks - test::failures << '/' << test::checks
              << " runtime checks passed\n";
    return test::failures == 0 ? 0 : 1;
}
