# Cavet Alarm Panel Wiring Guide

Cavet supports two deployment topologies inside your existing alarm cabinet: **Replacement Mode** (replacing an obsolete panel motherboard while keeping its 12V battery-backed power supply and all wired sensors) and **Parallel / Tap Mode** (running alongside a working legacy panel).

> **Safety First:** Disconnect 230V AC mains power and unplug the panel's 12V SLA backup battery before touching any wiring inside the alarm cabinet. Confirm all terminals are de-energized with a multimeter.

## 1. Powering Cavet (12V DC SELV)

Connect Cavet `AUX+12V` and `AUX_GND` on terminal block `J1` to the alarm panel's regulated 12V DC auxiliary output (typically labeled `+12V / AUX+` and `GND / COM / -`).

- Accepted voltage range: **5V to 24V DC** (nominal 12V–13.8V DC from a 12V SLA float-charged panel rail).
- Typical draw: **~85 mA** at 12V DC (Wi-Fi active, all 8 optocouplers closed).
- Because the panel's 12V SLA backup battery powers the `AUX` rail during blackouts, Cavet stays online during mains power outages as long as your router/AP is on a UPS.

## 2. Understanding Wired Sensor Loops (NC, NO, and EOL Resistors)

Most residential wired sensors (PIRs, magnetic door/window contacts, tamper switches) are **Normally Closed (NC)**:
- **Resting (secure):** The sensor contact is closed, keeping the loop continuous.
- **Tripped (open / motion / wire cut):** The sensor opens the contact, breaking the loop.

### Replacement Mode (Recommended)
1. Keep the sensor's `+12V` and `GND` power wires connected to the panel's `AUX+12V` / `AUX_GND` (for powered PIRs and glass-break detectors).
2. Wire one side of the sensor's alarm contact to `AUX+12V` and the other side to Cavet `Z1..Z8`.
3. Tie Cavet `COM1` / `COM2` to `AUX_GND`.
4. **EOL Resistors (`2.2 kΩ` – `10 kΩ`):**
   - **Series EOL resistor (`2.2 kΩ` or `4.7 kΩ`)**: Still works in most 12V loops because the `LTV-847` optocoupler triggers reliably down to ~1.5 mA (`12V / (2.2k + 4.7k) ≈ 1.6 mA`). For maximum noise margin, remove or bypass the EOL resistor at the cabinet when using Cavet in Replacement Mode.
   - **Double-EOL (DEOL / balanced tamper + alarm)**: Remove the panel-side EOL resistor or measure loop voltage with a multimeter; Cavet's digital optocoupler inputs detect open vs closed loop transitions.

### Parallel / Tap Mode (Keeping Legacy Panel Active)
When tapping zones in parallel with an existing **Bentel, Elkron, Tecnoalarm, Paradox, or DSC** panel:
- **Do NOT** wire Cavet `Z1..Z8` directly across a balanced EOL zone if the panel measures exact loop resistance (the `2.2 kΩ` optocoupler input load will shift the panel's EOL resistance and cause a tamper/trouble fault).
- Instead, use **high-impedance tap / panel PGM outputs**, or wire **dry-contact magnetic reed switches** / unused auxiliary relay contacts on PIRs to Cavet, and use Cavet `OUT2` as a **keyswitch arm/disarm input** wired to a spare programmable zone on the legacy panel.

## 3. Panel-Specific Quick Reference

| Brand / Series | Aux 12V Rail | Typical Zone Terminals | Keyswitch / Arm Input | Notes |
|---|---|---|---|---|
| **Bentel** (KY0, Absoluta, Norma) | `+AUX / -AUX` | `T1..T8` + `COM` | Programmable zone as `Keyswitch` | Standard 12V NC or 10 kΩ EOL. Remove EOL for replacement mode. |
| **Elkron** (MP110, MP500, Medea) | `+12V / GND` | `L1..L8` + `C` | Programmable input (`Chiave`) | Check siren output polarity (`+N` / `-N` active-low on older MP series). |
| **Tecnoalarm** (TP4, TP8, TP20) | `+F / -F` | `Z1..Z8` + `COM` | Programmable key input | TP-series uses 12V NC or balanced 10 kΩ/15 kΩ loops. |
| **Paradox** (SP, MG, EVO) | `AUX+ / AUX-` | `Z1..Z8` + `COM` | Keyswitch zone (1 kΩ EOL) | `AUX+` fuses at 1.1A; plenty of headroom for Cavet. |
| **DSC** (PowerSeries PC1616/1832/1864) | `AUX+ / AUX-` | `Z1..Z8` + `COM` | Momentary or maintained keyswitch zone | Classic 5.6 kΩ EOL; bypass EOL in replacement mode. |

## 4. Wiring `OUT1` (Siren/Strobe) and `OUT2` (Aux / Keyswitch)

Both `OUT1_A/B` and `OUT2_A/B` are **galvanically isolated dry-contact PhotoMOS outputs** rated up to **60V DC, 500 mA continuous**:
- **Self-powered outdoor siren (trigger input):** Wire `OUT1_A/B` to the siren's low-current trigger terminal (`+B` / `TRIG` / `GO-`), which typically draws < 20 mA.
- **High-current indoor/outdoor sounder (> 400 mA):** Drive a standard 12V automotive/DIN relay coil (~40 mA) via `OUT1_A/B` and switch the 12V siren load through the relay contacts.
- **Legacy panel keyswitch arm/disarm:** Wire `OUT2_A/B` across the legacy panel's keyswitch zone terminal and `COM`.

## 5. Home Assistant + Alarmo Setup

1. Power Cavet; connect to its setup AP or provision Wi-Fi and Bearer token.
2. Home Assistant automatically discovers `_cavet._tcp.local.` via Zeroconf.
3. Enter the Bearer token during setup to expose:
   - `alarm_control_panel.cavet_<id>` (direct local arm/disarm)
   - `binary_sensor.cavet_<id>_zone_1` … `zone_8` + `tamper` (use directly inside **Alarmo** if you prefer Home Assistant to manage arming modes, PINs, and notifications)
   - `switch.cavet_<id>_siren` and `switch.cavet_<id>_aux`
