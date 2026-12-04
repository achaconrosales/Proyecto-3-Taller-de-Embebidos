#pragma once
#include <stddef.h>
#include <stdint.h>

struct TiltTimer {
    uint32_t started = 0, lastOpening = 0;
    bool tracking = false, active = false, releasing = false;
    uint32_t stableSince = 0;
    bool update(bool closed, uint32_t openings, uint32_t now) {
        if (active) {
            if (closed || !releasing || openings != lastOpening) stableSince = now;
            releasing = !closed;
            lastOpening = openings;
            if (releasing && now - stableSince >= 300) {
                active = tracking = releasing = false;
            }
            return active;
        }
        if (!tracking || openings != lastOpening) started = now;
        lastOpening = openings;
        tracking = closed;
        active = closed && now - started >= 5000;
        return active;
    }
};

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