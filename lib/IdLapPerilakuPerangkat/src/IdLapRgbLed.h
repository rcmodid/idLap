#pragma once

// Call after IR has reserved HAL TX channel 0; RGB reserves channel 1.
bool idLapRgbBegin();
void idLapRgbWrite(unsigned long rgb);
