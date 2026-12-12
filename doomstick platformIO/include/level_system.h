#ifndef LEVEL_SYSTEM_H
#define LEVEL_SYSTEM_H
// stub - level system removed in doomstick
inline void startAppTracking(const char*) {}
inline void updateAppXP() {}
inline bool isReconApp(const char*) { return false; }
inline bool isOffensiveApp(const char*) { return false; }
inline void resetXPData() {}
inline uint32_t getTotalUptimeSeconds() { return millis() / 1000UL; }
#endif
