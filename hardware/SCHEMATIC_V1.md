# Cavet Schematic Architecture v1

## Functional Blocks

```
+-----------------------+       +---------------------+       +----------------------+
| Alarm Panel 12V AUX   |       | Power Stage         |       | ESP32-C6-MINI-1-N4   |
| (5-24V DC, SELV)      |------>| PTC + SMBJ18A TVS   |------>| Wi-Fi 6 (BLE off)    |
|                       |       | SS34 OR-ing         |       | GPIO6/7 I2C Master   |
| USB-C 5V (Bench)      |------>| TPS560430 -> 3.3V   |       | GPIO3  /INT          |
+-----------------------+       +---------------------+       | GPIO2  TAMPER_N      |
                                                              | GPIO4  OUT1 (Siren)  |
+-----------------------+       +---------------------+       | GPIO5  OUT2 (Aux)    |
| 8x Wired Zones        |------>| 2x LTV-847 Quad     |------>| PCF8574 (0x20)       |
| (PIR / Magnetic / EOL)|       | Optocouplers (5 kV) |       | P0..P7 -> Z1..Z8     |
+-----------------------+       +---------------------+       +----------------------+
                                                                      |        |
                                                                      v        v
                                                              +----------------------+
                                                              | 2x TLP222A PhotoMOS  |
                                                              | OUT1: Siren/Strobe   |
                                                              | OUT2: Aux/Keyswitch  |
                                                              +----------------------+
```

## Detailed Circuit Notes

1. **Power Entry & Surge Protection:**
   - `AUX+12V` passes through a `500 mA` PTC polyfuse (`F1`), then is clamped to `AUX_GND` by `D1` (`SMBJ18A`, 18V standoff, 29.2V max clamp) to survive inductive spikes from alarm panel sirens and long cable runs.
   - `D2` (`SS34`) provides reverse-polarity protection and OR-ing with USB-C `VBUS` (`D3`, `SS34`).
   - `U2` (`TPS560430XFDBVR`) regulates the combined 5–24V rail down to `3.3V` with `L1 = 10 µH` and feedback divider `R1 = 100 kΩ` / `R2 = 43.2 kΩ`.
2. **Optoisolated Zone Front-End (×8 channels):**
   - Each zone input `Zx` connects through `R_Zx = 2.2 kΩ` (0805) to the LED anode of an `LTV-847` channel; all LED cathodes share the isolated field `COM` rail (wired to `AUX_GND` on the panel).
   - At 12V DC, LED forward current is `(12V - 1.2V) / 2.2 kΩ ≈ 4.9 mA`, well within the `LTV-847` CTR sweet spot while dissipating only `53 mW` per resistor.
   - At 24V DC (industrial panels), current is `~10.4 mA` (`230 mW`), within 0805 250 mW pulse rating (use 1206 or `3.3 kΩ` for continuous 24V installations).
   - On the logic side, each phototransistor emitter ties to logic `GND` and collector ties to `PCF8574` pin `Px` with a `10 kΩ` pull-up to `3.3V` and `100 nF` capacitor to `GND` for hardware EMI filtering.
   - Logic convention: when the external loop is **closed** (12V present on `Zx`), the optocoupler conducts and `Px` reads `LOW (0)`. When the loop **opens** (NC sensor tripped or wire cut), the optocoupler turns off and `Px` reads `HIGH (1)`. Firmware polarity (`nc: true/false`) handles both NC and NO sensors cleanly.
3. **Galvanically Isolated Outputs (`OUT1`, `OUT2`):**
   - `GPIO4` and `GPIO5` each have a `10 kΩ` pull-down resistor to `GND` so outputs stay strictly OFF during MCU reset or deep sleep.
   - A `330 Ω` series resistor limits LED drive to `~6 mA` into `U6`/`U7` (`TLP222A` PhotoMOS).
   - Output terminals `OUT1_A/B` and `OUT2_A/B` behave as polarity-independent dry contacts (up to 60V DC, 500 mA continuous, `R_on < 2 Ω`).
4. **Tamper Loop (`TAMPER_N`):**
   - `GPIO2` is pulled up to `3.3V` via `10 kΩ` and routed to `J2` (`TAMP` / `GND`) as well as an optional on-board micro-switch for enclosure lid detection.
