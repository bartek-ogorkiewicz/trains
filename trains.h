// Trains module: wagons, locomotives and depots from which a dispatcher
// assembles trains.
//
// Authors: Bartosz Ogórkiewicz, Mateusz Sawicki

#ifndef TRAINS_H
#define TRAINS_H

#include <initializer_list>
#include <cstddef>
#include <utility>
#include <ostream>
#include <string>
#include <string_view>
#include <compare>
#include <deque>
#include <queue>
#include <unordered_map>
#include <mutex>
#include <functional>
#include <array>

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
        // All WagonType values are handled above.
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
        // All WagonType values are handled above.
        std::unreachable();
    }
} // trains_details

class WagonSeries {
    private:
        WagonType type_;
        std::size_t seats_;
    public:
        explicit constexpr WagonSeries(WagonType type, std::size_t seats)
            : type_(type),
              seats_(seats) {
        }
        // Not explicit: allows implicit conversion from WagonType.
        constexpr WagonSeries(WagonType type)
            : WagonSeries(type, trains_details::standard_seats(type)) {
        }

        constexpr WagonType type() const {
            return type_;
        }
        constexpr std::size_t seats() const {
            return seats_;
        }

        constexpr bool operator==(const WagonSeries& other) const = default;

        // Hidden friend: found only for WagonSeries arguments,
        // so 'cout << WagonType::X' does not compile.
        friend std::ostream& operator<<(std::ostream& os, const WagonSeries& series) {
            os << '[' << trains_details::type_name(series.type_)
                << ", miejsca: " << series.seats_ << ']';
            return os;
        }
};

inline constexpr WagonSeries STANDARD_FIRST_CLASS(WagonType::FIRST_CLASS);
inline constexpr WagonSeries STANDARD_SECOND_CLASS(WagonType::SECOND_CLASS);
inline constexpr WagonSeries STANDARD_SLEEPER(WagonType::SLEEPER);
inline constexpr WagonSeries STANDARD_DINING(WagonType::DINING);

class Wagon {
    public:
        using unique_id_t = std::size_t;
    private:
        inline static constinit std::size_t in_service_count_ = 0;
        inline static constinit std::size_t ever_built_count_ = 0;
        static constexpr unique_id_t NO_NUMBER = 0;

        unique_id_t number_ = NO_NUMBER;
        // Placeholder for empty wagons (WagonSeries has no default constructor).
        WagonSeries series_ = STANDARD_FIRST_CLASS;

        void build_new() {
            number_ = ++ever_built_count_;
            ++in_service_count_;
        }
    public:
        Wagon() = default;
        explicit Wagon(WagonSeries series) : series_(series) {
            build_new();
        }
        // Copying builds a new wagon of the same series.
        Wagon(const Wagon& other) : series_(other.series_) {
            if (other) {
                build_new();
            }
        }
        Wagon(Wagon&& other) noexcept
            : number_(std::exchange(other.number_, NO_NUMBER)),
              series_(other.series_) {
        }

        // Only non-empty wagons are counted as in service.
        ~Wagon() {
            if (*this) {
                --in_service_count_;
            }
        }

        // Rebuilds this wagon to match other - a non-empty wagon keeps its number.
        Wagon& operator=(const Wagon& other) {
            if (this != &other) {
                if (*this && other) {
                    series_ = other.series_;
                }
                else if (other) {
                    series_ = other.series_;
                    build_new();
                }
                else if (*this) {
                    --in_service_count_;
                    number_ = NO_NUMBER;
                }
            }
            return *this;
        }
        Wagon& operator=(Wagon&& other) noexcept {
            if (this != &other) {
                if (*this) {
                    --in_service_count_;
                }
                number_ = std::exchange(other.number_, NO_NUMBER);
                series_ = other.series_;
            }
            return *this;
        }

        static std::size_t ever_built() {
            return ever_built_count_;
        }
        static std::size_t in_service() {
            return in_service_count_;
        }

        unique_id_t number() const {
            return number_;
        }
        WagonSeries series() const {
            return series_;
        }

        operator WagonSeries() const {
            return series_;
        }
        explicit operator bool() const {
            return number_ != NO_NUMBER;
        }

        // Wagons are compared by number only, so == can't be defaulted
        // (it would also compare series).
        bool operator==(const Wagon& other) const {
            return number_ == other.number_;
        }
        auto operator<=>(const Wagon& other) const {
            return number_ <=> other.number_;
        }

        friend std::ostream& operator<<(std::ostream& os, const Wagon& wagon) {
            if (wagon) {
                os << "Wagon nr " << wagon.number_ << ' ' << wagon.series_;
            }
            else {
                os << "Wagon pusty";
            }
            return os;
        }
};

class Locomotive {
    private:
        static constexpr std::string_view NO_DESIGNATION = "";
        static constexpr std::size_t NO_WAGONS = 0;

        std::string designation_;
        std::size_t max_wagons_;
    public:
        Locomotive() : designation_(NO_DESIGNATION), max_wagons_(NO_WAGONS) {
        }
        explicit Locomotive(std::string designation, std::size_t max_wagons)
            : designation_(designation.empty() ? "?" : std::move(designation)),
              max_wagons_(max_wagons) {
        }
        Locomotive(const Locomotive&) = delete;
        Locomotive(Locomotive&& other) noexcept
            : designation_(std::exchange(other.designation_, NO_DESIGNATION)),
              max_wagons_(std::exchange(other.max_wagons_, NO_WAGONS)) {
        }

        Locomotive& operator=(const Locomotive&) = delete;
        Locomotive& operator=(Locomotive&& other) noexcept {
            if (this != &other) {
                designation_ = std::exchange(other.designation_, NO_DESIGNATION);
                max_wagons_ = std::exchange(other.max_wagons_, NO_WAGONS);
            }
            return *this;
        }

        const std::string& designation() const {
            return designation_;
        }
        std::size_t max_wagons() const {
            return max_wagons_;
        }

        explicit operator bool() const {
            return !designation_.empty();
        }

        friend std::ostream& operator<<(std::ostream& os, const Locomotive& locomotive) {
            if (locomotive) {
                os << locomotive.designation_ << " (uciąg: " << locomotive.max_wagons_ << ')';
            }
            else {
                os << "brak lokomotywy";
            }
            return os;
        }
};

class Train {
    private:
        Locomotive locomotive_;
        // Unlike vector, deque never relocates stored wagons on push_back.
        std::deque<Wagon> wagons_;

        bool can_attach(const Wagon& wagon) const {
            return wagon && size() < capacity();
        }
    public:
        Train() = default;
        explicit Train(Locomotive&& locomotive, std::initializer_list<Wagon> wagons = {})
            : locomotive_(std::move(locomotive)) {
            // Elements of an initializer_list are const, so they can only be copied.
            for (const auto& wagon : wagons) {
                *this += wagon;
            }
        }
        Train(const Train&) = delete;
        Train(Train&& other)
            : locomotive_(std::move(other.locomotive_)),
              wagons_(std::move(other.wagons_)) {
            // A moved-from deque is not guaranteed to be empty.
            other.wagons_.clear();
        }

        Train& operator=(const Train&) = delete;
        Train& operator=(Train&& other) {
            if (this != &other) {
                locomotive_ = std::move(other.locomotive_);
                wagons_ = std::move(other.wagons_);
                other.wagons_.clear();
            }
            return *this;
        }

        std::size_t size() const {
            return wagons_.size();
        }
        std::size_t capacity() const {
            return locomotive_.max_wagons();
        }
        std::size_t seats() const {
            std::size_t total = 0;
            for (const auto& wagon : wagons_) {
                total += wagon.series().seats();
            }
            return total;
        }

        const Locomotive& locomotive() const {
            return locomotive_;
        }
        const Wagon& operator[](std::size_t index) const {
            return wagons_[index];
        }

        Train& operator+=(const Wagon& wagon) {
            if (can_attach(wagon)) {
                wagons_.push_back(wagon);
            }
            return *this;
        }
        Train& operator+=(Wagon&& wagon) {
            if (can_attach(wagon)) {
                wagons_.push_back(std::move(wagon));
            }
            return *this;
        }

        explicit operator bool() const {
            return static_cast<bool>(locomotive_);
        }

        friend std::ostream& operator<<(std::ostream& os, const Train& train) {
            os << "Skład: " << train.locomotive_;
            for (const auto& wagon : train.wagons_) {
                os << "\n\t" << wagon;
            }
            return os;
        }
};

class Depot {
    private:
        // Wagons wait in one FIFO queue per series, so releasing or counting wagons
        // of a series touches only that queue. WagonSeries has no ordering (the task
        // forbids <), hence a hash map keyed by series with its own hasher.
        struct WagonSeriesHash {
            // Mixer from boost::hash_combine; the constant is the golden
            // ratio's fractional part.
            static constexpr std::size_t GOLDEN_RATIO = 0x9e3779b9;

            static void hash_combine(std::size_t& seed, std::size_t value_hash) noexcept {
                seed ^= value_hash + GOLDEN_RATIO + (seed << 6) + (seed >> 2);
            }

            std::size_t operator()(const WagonSeries& series) const noexcept {
                std::size_t seed = 0;
                hash_combine(seed, std::hash<WagonType>{}(series.type()));
                hash_combine(seed, std::hash<std::size_t>{}(series.seats()));
                return seed;
            }
        };

        std::queue<Locomotive> locomotive_storage_;
        std::unordered_map<WagonSeries, std::queue<Wagon>, WagonSeriesHash> wagon_storage_;
        std::size_t total_wagons_ = 0;

    public:
        Depot() = default;

        Depot(const Depot&) = delete;
        Depot& operator=(const Depot&) = delete;

        Depot& operator+=(Locomotive&& locomotive) {
            if (locomotive) {
                locomotive_storage_.push(std::move(locomotive));
            }
            return *this;
        }
        Depot& operator+=(Wagon&& wagon) {
            if (wagon) {
                wagon_storage_[wagon.series()].push(std::move(wagon));
                ++total_wagons_;
            }
            return *this;
        }

        Locomotive release_locomotive() {
            if (!locomotive_storage_.empty()) {
                Locomotive first_locomotive = std::move(locomotive_storage_.front());
                locomotive_storage_.pop();
                return first_locomotive;
            }
            return {};
        }

        Wagon release_wagon(const WagonSeries& series) {
            auto it = wagon_storage_.find(series);
            if (it != wagon_storage_.end() && !it->second.empty()) {
                Wagon first_wagon = std::move(it->second.front());
                it->second.pop();
                --total_wagons_;
                // Drop the series entry once it has no wagons left.
                if (it->second.empty()) {
                    wagon_storage_.erase(it);
                }
                return first_wagon;
            }
            return {};
        }

        std::size_t locomotives() const {
            return locomotive_storage_.size();
        }
        std::size_t wagons() const {
            return total_wagons_;
        }
        std::size_t wagons(const WagonSeries& series) const {
            auto it = wagon_storage_.find(series);
            if (it != wagon_storage_.end()) {
                return it->second.size();
            }
            return 0;
        }
};

inline Depot& main_depot() {
    static Depot depot;
    static constexpr std::array<std::pair<std::string_view, std::size_t>, 2> LOCOMOTIVES = {{
        {"EU07-001", 8},
        {"EP09-020", 12},
    }};
    static constexpr std::array WAGONS = {
        STANDARD_FIRST_CLASS,
        STANDARD_SECOND_CLASS,
        STANDARD_SECOND_CLASS,
        STANDARD_SECOND_CLASS,
        STANDARD_SECOND_CLASS,
        STANDARD_SLEEPER,
        STANDARD_SLEEPER,
        STANDARD_DINING,
    };
    static std::once_flag filled;
    std::call_once(filled, [] {
        for (const auto& [designation, max_wagons] : LOCOMOTIVES) {
            depot += Locomotive(std::string(designation), max_wagons);
        }
        for (const auto& series : WAGONS) {
            depot += Wagon(series);
        }
    });
    return depot;
}

class Dispatcher {
    private:
        Depot& assigned_depot_;
    public:
        explicit Dispatcher(Depot& depot = main_depot()) : assigned_depot_(depot) {
        }
        Dispatcher(Depot&&) = delete;
        Dispatcher(const Dispatcher&) = default;

        Dispatcher& operator=(const Dispatcher&) = delete;

        const Depot& yard() const {
            return assigned_depot_;
        }

        Train assemble(const WagonSeries& series, std::size_t number_of_wagons) {
            if (assigned_depot_.locomotives() == 0) {
                return {};
            }

            Train train(assigned_depot_.release_locomotive());

            while (number_of_wagons > 0 && assigned_depot_.wagons(series) > 0
                && train.size() < train.capacity()) {
                train += assigned_depot_.release_wagon(series);
                --number_of_wagons;
            }
            return train;
        }
};

#endif
