include keyboards/neo/wireless/wireless.mk

PLATFORM_KEY = chibios
BOOTLOADER = wb32-dfu

DEBOUNCE_TYPE = custom
SRC += quantum/debounce/asym_eager_defer_pk_qs.c

VIA_ENABLE = yes