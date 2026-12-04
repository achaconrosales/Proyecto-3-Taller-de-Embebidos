#include "control.h"
#include <cassert>

int main() {
    TiltTimer tilt;
    assert(!tilt.update(true, 0, 0));
    assert(!tilt.update(true, 0, 4999));
    assert(!tilt.update(true, 1, 5000));
    assert(!tilt.update(true, 1, 9999));
    assert(tilt.update(true, 1, 10000));
    assert(tilt.update(true, 1, 10100));
    assert(tilt.update(false, 2, 10150));
    assert(tilt.update(true, 2, 10200));
    assert(tilt.update(true, 2, 25000));
    assert(tilt.update(false, 3, 25100));
    assert(tilt.update(false, 4, 25350));
    assert(tilt.update(false, 4, 25649));
    assert(!tilt.update(false, 4, 25650));
    assert(!tilt.update(true, 4, 26000));
    assert(tilt.update(true, 4, 31000));
    assert(!thermostat(false, true, 7.5, 8));
    assert(thermostat(false, true, 8, 8));
    assert(thermostat(true, true, 7.5, 8));
    assert(!thermostat(true, true, 7, 8));
    assert(!thermostat(true, false, 20, 8));
    History<int, 300> history;
    for (int value = 0; value < 320; ++value) history.push(value);
    assert(history.count == 300 && history.lost == 20 && history.at(0) == 20);
    history.pop(20);
    assert(history.at(0) == 40 && history.at(279) == 319);
}