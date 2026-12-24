# Cavet Prototype BOM (Bench & Panel Retrofit Build)

This BOM lets you build a fully functional 8-zone wired alarm retrofit prototype using off-the-shelf breakout modules before ordering the integrated v1 PCB.

| Qty | Component | Suggested Part / Module | Purpose | Est. Unit Cost (EUR) |
|---:|---|---|---|---:|
| 1 | ESP32-C6 DevKit | ESP32-C6-DevKitC-1 (or ESP32-C6-MINI-1 breakout) | Wi-Fi 6 MCU (BLE disabled in firmware) | 7.00 |
| 1 | 8-bit I2C GPIO Expander | PCF8574 breakout board (I2C addr `0x20`) | Reads 8 optoisolated zone inputs | 1.50 |
| 2 | Quad Optocoupler | LTV-847 (DIP-16) or 2× 4-ch PC817 optoisolator modules | Galvanic isolation for 8× 12V NC/NO zone loops | 2.50 |
| 1 | Wide-Input Buck Converter | 5–24V to 3.3V / 5V module (TPS560430 / MP1584) | Powers MCU from alarm panel 12V DC aux rail | 2.00 |
| 2 | Isolated PhotoMOS / Relay | TLP222A (DIP-4) or 2-ch 5V opto-relay module | `OUT1` siren/strobe trigger, `OUT2` aux/keyswitch | 2.00 |
| 1 | TVS Protection Diode | SMBJ18A (18V bidirectional or unidirectional) | Surge/ESD clamp on panel 12V DC rail | 0.40 |
| 8 | Zone Input Resistors | 2.2 kΩ 0.25W 1% resistors | Optocoupler LED current limit (~5 mA at 12V) | 0.20 |
| 1 | Pluggable Screw Terminals | 3.5 mm pitch removable terminal blocks (12-pin + 6-pin) | Easy panel wiring & serviceability | 2.50 |
| 1 | Enclosure | 3D-printed `enclosure/cavet_proto_case.stl` (PETG/ABS) | 72 × 42 × 18 mm protective case inside alarm cabinet | 1.00 |

**Estimated Prototype Total:** ~€22.

## Bench Wiring Notes

1. **Power rail**: Connect the alarm panel `12V AUX` (+12V and `GND`) through the `SMBJ18A` TVS diode to the buck regulator input. Never connect both panel 12V and USB-C 5V without the Schottky OR-ing diodes (`SS34`) present on the v1 PCB.
2. **Zone inputs (Z1–Z8)**: Each zone loop feeds the anode of an `LTV-847` channel through a `2.2 kΩ` resistor (12V rail → sensor contact → `Zx` terminal → 2.2 kΩ → optocoupler LED → `COM`). The phototransistor collector pulls the corresponding `PCF8574` pin `P0–P7` low when the loop is closed.
3. **Outputs (`OUT1`, `OUT2`)**: Drive the `TLP222A` LEDs from `GPIO4` (`OUT1`, siren/strobe) and `GPIO5` (`OUT2`, aux/keyswitch) via `330 Ω` series resistors. Both outputs default to open-circuit (safe off) on reset.
4. **Tamper input**: Connect the enclosure/cabinet tamper switch between `GPIO2` and `GND` (internal pull-up enabled; open = tamper active).
