#pragma once

#include <stddef.h>
#include <stdint.h>

#if defined(IDLAP_AKTIF_BLE) && IDLAP_AKTIF_BLE
void idLapBleBegin();
bool idLapBleReady();
size_t idLapBleRead(char* data, size_t capacity, uint32_t& session);
void idLapBlePublish(const char* frame);
// A command reply belongs only to the stream that supplied the command.
void idLapBleReply(const char* frame, uint32_t session);
uint32_t idLapBleDrops();
#else
inline void idLapBleBegin() {}
inline bool idLapBleReady() { return false; }
inline size_t idLapBleRead(char*, size_t, uint32_t&) { return 0; }
inline void idLapBlePublish(const char*) {}
inline void idLapBleReply(const char*, uint32_t) {}
inline uint32_t idLapBleDrops() { return 0; }
#endif
