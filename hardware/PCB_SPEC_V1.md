# Cavet PCB Specification v1

## Mechanical & Stackup

- **Board Dimensions:** `68.0 × 38.0 mm`, 1.6 mm FR-4, 2-layer, 1 oz copper, ENIG or HASL lead-free finish.
- **Mounting Holes:** 4× M2.5 non-plated holes (`2.7 mm` drill, `5.0 mm` courtyard) at `(3.5, 3.5)`, `(64.5, 3.5)`, `(3.5, 34.5)`, `(64.5, 34.5)` mm.
- **RF Keepout:** `ESP32-C6-MINI-1-N4` placed at the top-right edge (`+X`), with PCB antenna overhanging or over a full copper keepout zone (no ground plane under antenna).
- **Connectors:**
  - Bottom long edge (`-Y`): Removable 3.5 mm screw terminal block `J1` (12-pin: `Z1..Z8`, `COM1`, `COM2`, `AUX+12V`, `AUX_GND`).
  - Top long edge (`+Y`): Removable 3.5 mm screw terminal block `J2` (6-pin: `OUT1_A`, `OUT1_B`, `OUT2_A`, `OUT2_B`, `TAMP`, `GND`).
  - Left short edge (`-X`): USB-C 16-pin receptacle (`J3`) for flashing, serial console, and optional 5V bench power.

## Power Architecture

- **Primary Input (`AUX+12V`, 5–24V DC):** Protected by a resettable PTC fuse (`MF-MSMF050`, 500 mA hold), reverse-polarity Schottky diode (`SS34`), and `SMBJ18A` TVS surge suppressor.
- **Buck Regulator (`U2`):** `TPS560430XFDBVR` (SOT-23-6, 4–36V input, 600 mA output) configured for `3.3V` output (10 µH shielded inductor + 22 µF X5R output capacitance).
- **USB-C 5V Input:** OR-ed via a second `SS34` diode into an `AMS1117-3.3` or `ME6211C33` LDO (or directly into the `TPS560430` input rail after the OR-ing diodes) so the board seamlessly survives power transitions without back-feeding USB or the alarm panel.

## Isolation & Protection

- **Zone Inputs (`Z1–Z8`):** Two `LTV-847` quad optocouplers (`U3`, `U4`, 5 kVrms isolation) provide full galvanic separation between the field sensor wiring (12V panel domain) and the 3.3V MCU logic domain. Each input includes a `2.2 kΩ` 0805 current-limiting resistor (~4.8 mA at 12V DC), a `100 nF` RC hardware noise filter, and an ESD diode array (`USBLC6-2SC6` / TVS protection on the common rail).
- **Zone Expander (`U5`):** `PCF8574T` (SOIC-16, I2C address `0x20`) reads `Z1–Z8` with `10 kΩ` pull-ups to `3.3V` and asserts active-low `/INT` on `GPIO3` on any zone edge for sub-millisecond change detection.
- **Isolated Outputs (`OUT1`, `OUT2`):** Two `TLP222A` (or `AQY212EH`) PhotoMOS solid-state relays (60V DC/AC peak, 500 mA continuous, 2.5 kVrms isolation). Solid-state switching eliminates relay coil click and contact wear, supports both dry-contact keyswitch zones and 12V siren triggers, and stays open-circuit during MCU boot.

## GPIO Allocation (`ESP32-C6-MINI-1-N4`)

| GPIO | Function | Notes |
|---|---|---|
| `GPIO2` | `TAMPER_N` | Active-low cabinet/enclosure tamper switch (internal pull-up) |
| `GPIO3` | `PCF_INT_N` | Active-low interrupt from `PCF8574` zone expander |
| `GPIO4` | `OUT1_CTRL` | Active-high drive to `OUT1` PhotoMOS (siren/strobe) |
| `GPIO5` | `OUT2_CTRL` | Active-high drive to `OUT2` PhotoMOS (aux/keyswitch) |
| `GPIO6` | `I2C_SDA` | 400 kHz I2C bus to `PCF8574` (`4.7 kΩ` pull-up) |
| `GPIO7` | `I2C_SCL` | 400 kHz I2C bus to `PCF8574` (`4.7 kΩ` pull-up) |
| `GPIO8` | `STATUS_LED` | On-board status / alarm indicator LED |
| `GPIO9` | `BTN_BOOT` | Multi-function button (short press: local test, 10 s hold: factory reset) |
| `GPIO12/13` | `USB_D-/D+` | Native USB-Serial/JTAG flashing & debug |
