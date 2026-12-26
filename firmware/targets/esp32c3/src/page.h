// The fitter's phone page. The box opens its own Wi-Fi, nothing goes to the internet.
#pragma once
#include "chip_hal.h"
#include "sanket.h"
namespace page {
void open(sanket::Sanket& box, ChipHal& hal);     // for 10 minutes
void serve();
bool isOpen();
}
