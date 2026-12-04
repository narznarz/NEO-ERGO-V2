# Vial keymap for Linworks FAve60A (NARZ port, 2026)
VIA_ENABLE = yes
VIAL_ENABLE = yes
VIALRGB_ENABLE = yes
LTO_ENABLE = yes

# Asymmetric eager-press / defer-release per-key debounce (same as the VIA line)
DEBOUNCE_TYPE = asym_eager_defer_pk
DEBOUNCE = 5

# EEPROM budget.
# The STM32F072 has no EEPROM, so QMK emulates one in internal flash. The
# default driver for this MCU (STM32F072xB) is the legacy emulated-flash
# driver, which only exposes a 1KB logical EEPROM -- 8 dynamic layers alone
# need 8 * 5 * 15 * 2 = 1200B, so that would overflow.
# The wear-levelling driver with an 8KB backing store gives a 4KB logical
# EEPROM (half the backing size), which fits 8 layers plus every Vial feature:
#   EECONFIG + VIA magic + layout options      41B
#   dynamic keymap 8 * 5 * 15 * 2            1200B
#   qmk settings / tap dance / combo /
#   key override / alt repeat                 ~1200B (32 entries each)
#   macro pool                                ~1.6KB
# The backing store occupies the last 8KB of the 128KB flash.
EEPROM_DRIVER = wear_leveling
WEAR_LEVELING_DRIVER = embedded_flash
