#pragma once

// Call after IR has reserved HAL TX channel 0; core NeoPixel reserves channel 1.
bool idLapRgbBegin();
void idLapRgbWrite(unsigned long rgb);
