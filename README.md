# Compact IR Remote

Ultra-low power, battery-operated 11-button compact infrared remote. Designed specifically for maximum battery longevity, miniature form factor, and reliable NEC IR protocol transmission.

---

## Hardware

* **Microcontroller:** CH32V003A4M6
* **Power Management & Charging:**
  * **Charging Interface:** USB Type-C + **LP4054** Li-Ion/Li-Po charger IC
  * **Charging Indicator:** Dedicated charge status LED
  * **Battery Protection:** **XB5352A** integrated Li-Ion protection IC (overcharge, overdischarge, overcurrent, and short-circuit protection)
* **Keypad:** 11-button matrix layout (3 rows x 4 columns, 11 active keys)
* **IR Transmitter:** 38 kHz modulated infrared LED driver
* **Enclosure Dimensions:** **25 mm x 34.5 mm x 21 mm**
* **IDE / Toolchain:** MounRiver Studio II

---

## Power Optimization & Code Architecture

### 1. Ultra-Low Standby Power Consumption
* The MCU spends 99.9% of its operational life in **STANDBY Mode**.
* Result: Quiescent current consumption is kept in the **microampere** range, keeping battery self-discharge practically identical to idle drain.

### 2. EXTI Interrupt Wakeup
* Hardware wake-up is triggered via **PA1 pin mapped to EXTI Line 1** (Rising Edge).
* Pressing any matrix key routes a wake-up pulse to PA1, instantly bringing the MCU out of STANDBY mode.

### 3. Dynamic GPIO Power Management
* **Idle / Standby Mode (`gpio_idle_for_standby`):**
  * Row Pins (ROW1..ROW3): Set to Floating Input (`GPIO_Mode_IN_FLOATING`).
  * Column Pins (COL1..COL4): Configured with internal Pull-Up (`GPIO_Mode_IPU`) to drive wake-up line.
  * IR Pin (PD4): Driven LOW to eliminate leakage current across the IR LED circuit.
* **Active Mode (`matrix_init_scan_mode`):**
  * Pins reconfigure dynamically to active matrix scan (Push-Pull outputs, Pull-Down inputs) only for key detection and transmission.

### 4. Software Debounce & Release Detection
* Dual-stage 5 ms sampling filtering ensures immunity against mechanical contact bounce.
* **Ghosting Prevention:** Rejects inputs if multiple matrix intersections are registered simultaneously.
* Post-transmission logic locks in `wait_all_released()` to wait for complete key release, eliminating useless re-transmissions and saving energy before dropping back to STANDBY mode.

---

## Mapped NEC Infrared Codes

Uses a standard 32-bit **NEC IR Protocol** (~38.46 kHz carrier frequency, generated via 13 µs software bit-banging modulation).

| Key | Function | Matrix Position (Row, Col) | NEC Code (Hex) |
| :--- | :--- | :---: | :---: |
| **1** | Power | Row 0, Col 0 | `0x20DF10EF` |
| **2** | Input | Row 0, Col 1 | `0x20DFD02F` |
| **3** | Settings | Row 0, Col 2 | `0x20DFC23D` |
| **4** | Vol + | Row 0, Col 3 | `0x20DF40BF` |
| **5** | Vol - | Row 1, Col 0 | `0x20DFC03F` |
| **6** | Back | Row 1, Col 1 | `0x20DF14EB` |
| **7** | Up | Row 1, Col 2 | `0x20DF02FD` |
| **8** | Down | Row 1, Col 3 | `0x20DF827D` |
| **9** | Left | Row 2, Col 0 | `0x20DFE01F` |
| **10** | Right | Row 2, Col 1 | `0x20DF609F` |
| **11** | OK | Row 2, Col 2 | `0x20DF22DD` |

(Signals can be customized)
---

## Pinout & Hardware Interface (CH32V003A4M6)

| Pin Function | MCU Pin | Configured Mode |
| :--- | :--- | :--- |
| **ROW 1..3** | PC1, PC2, PC3 | Input Pull-Down / Floating |
| **COL 1..3** | PC4, PC6, PC7 | Output Push-Pull / Input Pull-Up |
| **COL 4** | PD5 | Output Push-Pull / Input Pull-Up |
| **IR TX** | PD4 | Output Push-Pull (38kHz Carrier) |
| **EXTI Wake** | PA1 | EXTI Line 1 Interrupt (Rising Edge) |

---

## Building & Flashing

1. Open the project in **MounRiver Studio II**.
2. Connect your WCH-LinkE 3V3, GND, SWDIO to the corresponding solder pads. (from USB-C left to right: 3V3 [connects to BAT+], SWDIO, GND)
3. Build & Flash the compiled firmware.