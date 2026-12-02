VIA_ENABLE = yes
VIAL_ENABLE = yes
LTO_ENABLE = yes
VIALRGB_ENABLE = yes

# v2.50m: measurement build (make MEASURE=yes). Not active in normal builds.
ifeq ($(MEASURE), yes)
    OPT_DEFS += -DMEASURE_BUILD
    SEND_STRING_ENABLE = yes
endif

# Wireless/tri-mode from community port (UART RAW bridge over CH582F)
# NOTE: wireless md_raw.h hooks raw_hid_send by line numbers for upstream QMK;
# may conflict with vial-qmk's VIA/Vial raw HID implementation - build verification required.