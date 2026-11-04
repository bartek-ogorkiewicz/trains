#ifndef WAGON_H
#define WAGON_H

#include <cstddef>
#include <utility>

enum class WagonType {
    FIRST_CLASS,
    SECOND_CLASS,
    SLEEPER,
    DINING,
};

class WagonSeries {
    private:
        WagonType type_;
        size_t seats_;
        static constexpr size_t standard_seats(WagonType type) {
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
    public:
        constexpr bool operator==(const WagonSeries &other) const {
            return (type_ == other.type_ && seats_ == other.seats_);
        }
        constexpr WagonType type() const {
            return type_;
        }
        constexpr size_t seats() const {
            return seats_;
        }
};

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

namespace trains_details {

}

#endif
