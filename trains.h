#ifndef TRAINS_H
#define TRAINS_H

#include <cstddef>
#include <utility>
#include <ostream>

enum class WagonType {
    FIRST_CLASS,
    SECOND_CLASS,
    SLEEPER,
    DINING,
};

namespace trains_details {
    constexpr std::size_t standard_seats(WagonType type) {
        switch (type) {
            case WagonType::FIRST_CLASS:
                return 54;
            case WagonType::SECOND_CLASS:
                return 80;
            case WagonType::SLEEPER:
                return 30;
            case WagonType::DINING:
                return 32;
        }
        std::unreachable();
    }
    constexpr const char* type_name(WagonType type) {
        switch (type) {
            case WagonType::FIRST_CLASS:
                return "1 klasa";
            case WagonType::SECOND_CLASS:
                return "2 klasa";
            case WagonType::SLEEPER:
                return "sypialny";
            case WagonType::DINING:
                return "restauracyjny";
        }
        std::unreachable();
    }
} // trains_details

class WagonSeries {
    private:
        WagonType type_;
        std::size_t seats_;
    public:
        explicit constexpr WagonSeries(WagonType type, std::size_t seats) : type_(type), seats_(seats) {
        }
        constexpr WagonSeries(WagonType type) : WagonSeries(type, trains_details::standard_seats(type)) {
        }
        constexpr bool operator==(const WagonSeries &other) const = default;
        constexpr WagonType type() const {
            return type_;
        }
        constexpr std::size_t seats() const {
            return seats_;
        }
        friend std::ostream& operator<<(std::ostream& os, const WagonSeries& series) {
            os << '[' << trains_details::type_name(series.type_) << ", miejsca: " << series.seats_ << ']';
            return os;
        }
};

inline constexpr WagonSeries STANDARD_FIRST_CLASS(WagonType::FIRST_CLASS);
inline constexpr WagonSeries STANDARD_SECOND_CLASS(WagonType::SECOND_CLASS);
inline constexpr WagonSeries STANDARD_SLEEPER(WagonType::SLEEPER);
inline constexpr WagonSeries STANDARD_DINING(WagonType::DINING);

class Wagon {

};

class Locomotive {

};

class Train {

};

class Depot {

};

class Dispatcher {

};

#endif
