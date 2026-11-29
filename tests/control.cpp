#include "control.h"
#include <cassert>

int main() {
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