# Vial keymap for Linworks FAVE87H (NARZ port)
VIA_ENABLE = yes
VIAL_ENABLE = yes
VIALRGB_ENABLE = yes
LTO_ENABLE = yes

# Asymmetric eager-press / defer-release per-key debounce (same as VIA keymap)
DEBOUNCE_TYPE = asym_eager_defer_pk
DEBOUNCE = 5

# This vial-qmk base predates newer avr-gcc; benign warnings (e.g. set-but-not-
# used in tmk_core LUFA code) would otherwise fail the build via -Werror.
ALLOW_WARNINGS = yes

# Flash budget: the ATmega32U4 leaves 28,672B after Caterina, and the vial
# protocol alone overflows it. Disable vial features this keymap does not use
# (build_vial.mk defaults these to yes; keymap rules.mk is read first, so plain
# assignment wins). Kept: keymap editing, macros, combos, Vial RGB tab.
QMK_SETTINGS = no
TAP_DANCE_ENABLE = yes
KEY_OVERRIDE_ENABLE = no
LAYER_LOCK_ENABLE = no
REPEAT_KEY_ENABLE = no
CAPS_WORD_ENABLE = no
