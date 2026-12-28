#pragma once
#include <stdint.h>

#if defined(ARDUINO) && defined(IDLAP_PROFIL_DECODER) && IDLAP_AKTIF_BLE
void idLapBluetoothBegin();
void idLapBluetoothPublish(const char* frame, uint32_t session);
#endif
