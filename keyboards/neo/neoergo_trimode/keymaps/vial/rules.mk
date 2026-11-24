VIA_ENABLE = yes
VIAL_ENABLE = yes
LTO_ENABLE = yes
VIALRGB_ENABLE = yes

# Wireless/tri-mode from community port (UART RAW bridge over CH582F)
# NOTE: wireless md_raw.h hooks raw_hid_send by line numbers for upstream QMK;
# may conflict with vial-qmk's VIA/Vial raw HID implementation - build verification required.