#pragma once
#include <stddef.h>

inline bool thermostat(bool previous, bool valid, float temperature, float high) {
    if (!valid || temperature <= high - 1.0f) return false;
    return temperature >= high || previous;
}

template<class Record, size_t Capacity> struct History {
    Record records[Capacity]{};
    size_t first = 0, count = 0;
    unsigned lost = 0;
    void pop(size_t number) {
        first = (first + number) % Capacity;
        count -= number;
    }
    void push(const Record &record) {
        if (count == Capacity) { pop(1); ++lost; }
        records[(first + count++) % Capacity] = record;
    }
    const Record &at(size_t index) const { return records[(first + index) % Capacity]; }
};