# MEASURE_BUILD (v2.50m4) — QMK/Vial 펌웨어 속도 측정

형님이 나중에 **다른 기종 Vial-QMK 펌웨어** 속도 테스트할 때 쓰려고 보관. `MEASURE_BUILD`가 **안 켜지면 측정 코드는 컴파일 안 됨** (`#ifdef MEASURE_BUILD`). 안정판 v2.51 등 일반 빌드에는 영향 없음.

---

## 1. 무엇을 재는가

`matrix_scan_kb` / `rgb_matrix_indicators_advanced_kb` **호출 간격(interval)** vs **실행 시간(duration, t1−t0)**. `M4`는 duration 세분화. `timer_read32()` **ms 해상도**.

| 항목 | `M_*` | 위치 | 의미 |
|---|---|---|---|
| `sc` | (m_scan_max/cnt) | `matrix_scan_kb` | scan 간격 max + 횟수 |
| `ri` | (m_rgb_max) | `rgb_matrix_indicators_advanced_kb` | rgb 프레임 간격 max |
| `kb` | `M_KB=1` | `quantum/keyboard.c` + `main.c` | `keyboard_task` 전체 |
| `mtx` | `M_MTX=6` | `keyboard.c` | `matrix_task` |
| `ms` | `M_MSCAN=7` | `keyboard.c` | `matrix_scan` |
| `ac` | `M_ACT=8` | `keyboard.c` | `action_exec`(process_record→`send_keyboard_report`) |
| `q` | `M_QTM=9` | `keyboard.c` | `quantum_task` |
| `rb` | `M_RBT=10` | `keyboard.c` | `rgb_matrix_task`→`ws2812_flush` |
| `tl` | `M_TAIL=11` | `keyboard.c` | `keyboard_task` tail |
| `pre` | `M_PRE=0` | `quantum/main.c` | `protocol_pre_task` |
| `pst` | `M_PST=10` (!) | `main.c MEASURE_PST=2` (!) | `protocol_post_task` — **번호 충돌, `pst==rb`** |
| `hid` | `M_HID=3` | `main.c` | `raw_hid_task` |
| `def` | `M_DEF=4` | `main.c` | `deferred_exec_task` |
| `hk` | `M_HK=5` | `main.c` | `housekeeping_task` |
| `wr` | `M_WIRE=12` | `wireless.c housekeeping_task_kb` | `wireless_task` |
| `wl` | `M_WL=13` | `quantum/wear_leveling/wear_leveling.c` | `wear_leveling_write` duration + 횟수 |
| `con` | `M_CON=14` | `wear_leveling.c` | `wear_leveling_consolidate_force` duration + 횟수 (SPI block erase + rewrite) |
| (nkro) | `m_nkro_*` | `wireless_send_nkro` | `while(smsg_is_busy())` drain; `M4` 포맷엔 안 나옴 |

`measure_rec(id, d)`, `measure_end_iter()`, `m_dur_max[]`, `m_dur_cnt[]`, `m_suppress_iter`. 

## 2. 출력

`KC_F13` → `measure_dump()`:

```
M4 sc:max/cnt ri:max kb:max(mtx:ms ac:q rb:tl) pre pst hid def hk wr wl/N con/N
```

- **`m_scan_last=0`, `m_rgb_last=0`, `m_scan_max=0`, `m_rgb_max=0`, `m_scan_cnt=0`, `m_dur_*=0`, `m_suppress_iter=true`, `measure_end_iter()`.** 
- **`send_string()` 자가 오염 방지** — `measure_dump`가 `matrix_scan_kb` 이후, `rgb_matrix_indicators_advanced_kb` 이전. `send_string` ~100자/200+ HID. `m_scan_last/m_rgb_last` 미초기화 시 **scan/rgb max ~200ms 허위**! 
- `m_scan_sum`, `m_rgb_cnt`, `m_rgb_sum`, `m_wire_*`, `m_post_*`, `m_freeze_*`, `m_idle_*` `M4` 미사용. 
- **`send_string` `M4`.** `TAP_CODE_DELAY=0`. 4슬롯 obqueue. 

## 3. 빌드 (이 보드 예; 다른 기종은 `KEYBOARD`/`KEYMAP`/`MCU` 조정)

```sh
# 메시지 안정 확인
make -j8 -r -R -f builddefs/build_keyboard.mk KEYBOARD=<kbd> KEYMAP=<map> \
  SKIP_GIT=1 SKIP_VERSION=1 VERBOSE=false COLOR=false SILENT=false QMK_BIN="true" \
  MEASURE=yes 2>&1
```

- 우리 `keymaps/vial/rules.mk`: `ifeq ($(MEASURE), yes)` → `OPT_DEFS += -DMEASURE_BUILD`, `SEND_STRING_ENABLE=yes`. 
- **`CONSOLE_ENABLE` 불필요** (WB32 USB endpoint 부족. `TIME_MS2I(100)`. `send_report`). 
- 스크립트: `C:\Users\VAINTS\AppData\Local\Temp\opencode\build_vial_measure.sh`. 
- `QMK_BIN="true"`면 `info_rules.mk` 수동. (이 트리는 `TARGET`별 `.build/obj_*/src`. `send_string`.) 

**`MEASURE=yes` 없으면 `MEASURE_BUILD` 안 켜짐.** v2.51 등 안전판 보존. 

## 4. 측정 방법

1. **`MEASURE=yes` 측정 빌드**. 
2. Vial에서 아무 키에 **`F13`** 할당. 
3. **메모장/빈 문서**. 타이핑 → **F13**. `M4`. 
4. **유선 / 무선 따로.** 

⚠️ `send_string`이 **키 입력을 생성**. 빈 문서에서. 

## 5. 유선 `M4` 결과 (Neo Ergo tri-mode WB32FQ95, v2.50m4)

```
sc:1/N ri:15 kb:1(mtx:1 ms:1 ac:0 q:1 rb:1 tl:1) pre:1 pst:1 hid:1 def:1 hk:1 wr:1 wl:0/0 con:0/0
```

`scan max~1`, `rgb max~15`, `kb/mtx/ms/ac/q/rb/tl/pre/pst/hid/def/hk/wr~1`, **`wl:0/0 con:0/0`.** ~90~230ms 블로킹 없음. **`M4` `send_string` 잘림.** `pst==rb`(`M_PST` 충돌). **측정 오염 전 `scan~229 rgb~236`는 `send_string`.** 

## 6. 알려진 한계 / 다른 기종 적용

- **`send_string` 출력 + `F13` → `wireless_send_nkro`.** 무선 `M4` `send_string` 잘림. → `send_string`→**raw HID/UART**, `TAP_CODE_DELAY`, `M4` 짧게. 
- **`M_PST` 번호 충돌** (`main.c MEASURE_PST=2` vs `M_PST=10=M_RBT`). `MEASURE_*`↔`M_*`. `MEASURE_DEF=4=M_DEF`. `M_DEF`. `m_dur_max`. 
- `M_KB` `main.c`+`keyboard.c` nested. 
- `M_WL`/`M_CON` SPI는 `wear_leveling_write`/`consolidate` **호출 시만**. `RGB`/키맵/Vial 저장 안 하면 0. 
- `timer_read32()` ms. `ws2812_flush`. `CH_CFG_ST_TIMEDELTA`. `USB` `send_report` **원본 `TIME_MS2I(100)`**; `usb_driver.c while(true) obqResetI retry`, `obqWriteTimeout`. **`TIME_MS2I(1)` 실험 무효(측정 오염).** 
- `kbd` `send_keyboard_report`. `wireless_send_nkro` (`while(smsg_is_busy())`, `smsg` 40, UART 115200). `NKRO`. 
- `M4` `scan`/`rgb` 간격 + `kb...` 실행시간. `scan/rgb max`는 `measure_dump` send_string 방지. 
- `rgb` `RGB_MATRIX`. `ws2812`. 

## 7. 안티그래비티

이 `M4` 코드는 안티그래비티가 구현. **`main.c MEASURE_*` ↔ `M_*` 번호(`M_PST`/`M_RBT`/`M_DEF`) 충돌**, `pst==rb`, `m_dur_max[2]`, 무선 `send_string`, `nkro` 출력. `M4`+`send_string`. (`M_PST`.)

## 8. 보관 파일

- `keyboards/neo/neoergo_trimode/neoergo_trimode.c` `#ifdef MEASURE_BUILD`. 
- `quantum/keyboard.c`, `quantum/main.c`, `quantum/wear_leveling/wear_leveling.c`, `keyboards/neo/wireless/wireless.c`, `tmk_core/protocol/chibios/usb_main.c`. 
- `keymaps/vial/rules.mk` `MEASURE`. 
- `C:\Users\VAINTS\AppData\Local\Temp\opencode\build_vial_measure.sh`. 
- `C:\opencode\vial_qmk\NeoErgo_trimode_vial_v2.50m4_NARZ.bin`. 
- 안정판 `NeoErgo_trimode_vial_v2.51_NARZ.bin`. 
