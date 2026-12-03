#pragma once

// Vial port for Linworks FAVE87H (NARZ, 2026)
// Base: VIA 4-stage RGB mod v04 (keymap identical to keymaps/via)

// Generated Vial keyboard UID (keep stable once released)
#define VIAL_KEYBOARD_UID {0xF4, 0x87, 0x2B, 0x6E, 0xA1, 0xC3, 0x5D, 0x09}

// Unlock combo: hold ESC (0,0) + F1 (0,2) while plugging in
#define VIAL_UNLOCK_COMBO_ROWS { 0, 0 }
#define VIAL_UNLOCK_COMBO_COLS { 0, 2 }

// keymap.c defines 2 layers; keep EEPROM budget for macros/combos on ATmega32U4 (1KB EEPROM)
#define DYNAMIC_KEYMAP_LAYER_COUNT 2

// Firmware version marker. keyboard.json (shared with the VIA build) says 0.0.4;
// the VIA line stays there, so the Vial line starts at 0.0.5 to keep the two
// lines distinguishable over USB (vial v02 = 0.0.5). Bump with each Vial release.
#undef DEVICE_VER
#define DEVICE_VER 0x0005

// Fixed BUILD_ID for the VIA EEPROM magic: stock vial-qmk generates a random
// BUILD_ID per build (util/build_id.py), which invalidates the EEPROM on every
// reflash. A constant keeps user settings across firmware updates of this port.
// Bump it only if the EEPROM layout ever changes incompatibly.
#define BUILD_ID 0x123456

// Flash budget: ATmega32U4 leaves 28,672B after the bootloader; the full 39-
// animation set from keyboard.json overflows it by ~6.5KB. Keep only the
// default effect (cycle_all) plus breathing and solid color; the effect enum
// indices stay stable so saved settings remain valid (disabled effects just
// render nothing). VIA firmware (keymaps/via) keeps the full set.
#undef ENABLE_RGB_MATRIX_ALPHAS_MODS
#undef ENABLE_RGB_MATRIX_GRADIENT_UP_DOWN
#undef ENABLE_RGB_MATRIX_GRADIENT_LEFT_RIGHT
#undef ENABLE_RGB_MATRIX_BAND_SAT
#undef ENABLE_RGB_MATRIX_BAND_VAL
#undef ENABLE_RGB_MATRIX_BAND_PINWHEEL_SAT
#undef ENABLE_RGB_MATRIX_BAND_PINWHEEL_VAL
#undef ENABLE_RGB_MATRIX_BAND_SPIRAL_SAT
#undef ENABLE_RGB_MATRIX_BAND_SPIRAL_VAL
#undef ENABLE_RGB_MATRIX_CYCLE_LEFT_RIGHT
#undef ENABLE_RGB_MATRIX_CYCLE_UP_DOWN
#undef ENABLE_RGB_MATRIX_RAINBOW_MOVING_CHEVRON
#undef ENABLE_RGB_MATRIX_CYCLE_OUT_IN
#undef ENABLE_RGB_MATRIX_CYCLE_OUT_IN_DUAL
#undef ENABLE_RGB_MATRIX_CYCLE_PINWHEEL
#undef ENABLE_RGB_MATRIX_CYCLE_SPIRAL
#undef ENABLE_RGB_MATRIX_DUAL_BEACON
#undef ENABLE_RGB_MATRIX_RAINBOW_BEACON
#undef ENABLE_RGB_MATRIX_RAINBOW_PINWHEELS
#undef ENABLE_RGB_MATRIX_RAINDROPS
#undef ENABLE_RGB_MATRIX_JELLYBEAN_RAINDROPS
#undef ENABLE_RGB_MATRIX_HUE_BREATHING
#undef ENABLE_RGB_MATRIX_HUE_PENDULUM
#undef ENABLE_RGB_MATRIX_HUE_WAVE
#undef ENABLE_RGB_MATRIX_PIXEL_RAIN
#undef ENABLE_RGB_MATRIX_PIXEL_FLOW
#undef ENABLE_RGB_MATRIX_PIXEL_FRACTAL
#undef ENABLE_RGB_MATRIX_SOLID_REACTIVE_SIMPLE
#undef ENABLE_RGB_MATRIX_SOLID_REACTIVE
#undef ENABLE_RGB_MATRIX_SOLID_REACTIVE_WIDE
#undef ENABLE_RGB_MATRIX_SOLID_REACTIVE_MULTIWIDE
#undef ENABLE_RGB_MATRIX_SOLID_REACTIVE_CROSS
#undef ENABLE_RGB_MATRIX_SOLID_REACTIVE_MULTICROSS
#undef ENABLE_RGB_MATRIX_SOLID_REACTIVE_NEXUS
#undef ENABLE_RGB_MATRIX_SOLID_REACTIVE_MULTINEXUS
#undef ENABLE_RGB_MATRIX_SPLASH
#undef ENABLE_RGB_MATRIX_MULTISPLASH
#undef ENABLE_RGB_MATRIX_SOLID_SPLASH
#undef ENABLE_RGB_MATRIX_SOLID_MULTISPLASH
#undef ENABLE_RGB_MATRIX_TYPING_HEATMAP
#undef ENABLE_RGB_MATRIX_DIGITAL_RAIN
#undef ENABLE_RGB_MATRIX_STARLIGHT
#undef ENABLE_RGB_MATRIX_STARLIGHT_DUAL_SAT
#undef ENABLE_RGB_MATRIX_STARLIGHT_DUAL_HUE
#undef ENABLE_RGB_MATRIX_RIVERFLOW
