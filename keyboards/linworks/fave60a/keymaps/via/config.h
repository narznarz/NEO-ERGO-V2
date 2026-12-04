#pragma once

// Firmware version marker. keyboard.json (upstream, official VIA build) says
// 1.0.0; this VIA build carries 1.0.1 so the debounce-improved firmware is
// identifiable over USB. The Vial line uses 1.1.0.
#undef DEVICE_VER
#define DEVICE_VER 0x0101
