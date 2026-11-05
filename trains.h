#ifndef TRAINS_H
#define TRAINS_H

#include <cstddef>
#include <utility>
#include <ostream>
#include <string>
#include <string_view>

enum class WagonType {
    FIRST_CLASS,
    SECOND_CLASS,
    SLEEPER,
    DINING,
};

namespace trains_details {
    inline constexpr std::string_view NO_DESIGNATION = "";
    inline constexpr std::size_t NO_WAGONS = 0;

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
    constexpr std::string_view type_name(WagonType type) {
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
    private:
        std::string designation_;
        std::size_t max_wagons_;
    public:
        explicit Locomotive(std::string designation, std::size_t max_wagons) : designation_(designation.empty() ? "?" : std::move(designation)), max_wagons_(max_wagons) {
        }
        Locomotive() : designation_(trains_details::NO_DESIGNATION), max_wagons_(trains_details::NO_WAGONS) {
        }
        const std::string& designation() const {
            return designation_;
        }
        std::size_t max_wagons() const {
            return max_wagons_;
        }
        explicit operator bool() const noexcept {
            return !designation_.empty();
        }
        Locomotive(Locomotive&& other) noexcept : designation_(std::exchange(other.designation_, trains_details::NO_DESIGNATION)), max_wagons_(std::exchange(other.max_wagons_, trains_details::NO_WAGONS)) {
        }
        Locomotive(const Locomotive&) = delete;
        Locomotive& operator=(const Locomotive&) = delete;
        Locomotive& operator=(Locomotive&& other) noexcept {
            if (this != &other) {
                designation_ = std::exchange(other.designation_, trains_details::NO_DESIGNATION);
                max_wagons_ = std::exchange(other.max_wagons_, trains_details::NO_WAGONS);
            }
            return *this;
        }
        friend std::ostream& operator<<(std::ostream& os, const Locomotive& locomotive) {
            if (locomotive) {
                os << locomotive.designation_ << " (uciąg: " << locomotive.max_wagons_ << ')';
            } else {
                os << "brak lokomotywy";
            }
            return os;
        }
};

class Train {

};

class Depot {

};

class Dispatcher {

};

#endif
