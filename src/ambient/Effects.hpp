#pragma once

#include "../keyboard/Device.hpp"

namespace ambient::effects {

Rgb mix(Rgb a, Rgb b, float t);
Rgb scale(Rgb c, float v);
float breath(float time, float period);

void garage(Device const& device, Overlay& out, Rgb first, Rgb second, float time);
void loading(Device const& device, Overlay& out, float progress);
void playFlash(Device const& device, Overlay& out, float age);
void progress(Device const& device, Overlay& out, Rgb color, float value);
void progressIdle(Device const& device, Overlay& out, Rgb color, float time);

}
