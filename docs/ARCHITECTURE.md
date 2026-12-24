# Cavet System Architecture

## Design Goals

1. **Zero Batteries, Zero Proprietary Lock-in:** Reuse existing wired PIR motion detectors, magnetic reed contacts, glass-break sensors, and cabinet tamper loops powered by the alarm panel's 12V DC battery-backed rail.
2. **Local-First Control & Alarmo Ready:** Expose all 8 zones, tamper state, local alarm state machine, and 2 isolated outputs directly on the LAN via mDNS (`_cavet._tcp.local.`) and an authenticated HTTP JSON API — zero cloud required.
3. **Fail-Safe Hardware & Firmware:** Galvanic optoisolation on all 8 zone inputs (`LTV-847`) and both outputs (`TLP222A`), hardware pull-downs keeping outputs off on boot, and an automatic siren timeout (`max_siren_s`, default `180 s`) so a stuck siren can never disturb neighbors indefinitely.
4. **Wi-Fi Only (No BLE):** Bluetooth is explicitly disabled (`btStop()`) at boot to reduce radio attack surface and simplify RED compliance.

## Operating Modes

```
                     +----------------------------------+
                     |   Existing Wired Alarm Sensors   |
                     | (8x NC/NO Zones + 12V AUX Rail)  |
                     +----------------+-----------------+
                                      | Galvanic optoisolation (LTV-847)
                                      v
+--------------------+    mDNS + HTTP (Bearer)   +------------------------+
| Home Assistant /   |<------------------------->|     Cavet ESP32-C6     |
| Alarmo (Local LAN) |                           | 8-Zone AlarmController |
+--------------------+                           | 2x PhotoMOS Outputs    |
                                                 +-----------+------------+
                                                             | Optional WSS (TLS 443)
                                                             v
                                                 +------------------------+
                                                 |  Self-Hosted Go Cloud  |
                                                 |  + Embedded Mobile PWA |
                                                 +------------------------+
```

## Local Alarm State Machine

The firmware embeds a self-contained `AlarmController` (also usable as a pure sensor/relay bridge when Home Assistant **Alarmo** owns the arming logic):

- **`disarmed`**: All zones are monitored and reported; siren output is off.
- **`arming`**: Exit delay countdown (`exit_delay_s`, default `30 s`) after an `arm_away` command before transitioning to `armed_away`.
- **`armed_home`**: Perimeter zones (configured as `perimeter: true`) trigger immediately or via entry delay; interior motion zones can be bypassed or excluded.
- **`armed_away`**: Any non-bypassed zone trip enters `pending` (if `entry_delay_s > 0`) or `triggered` immediately.
- **`pending`**: Entry delay countdown (`entry_delay_s`, default `20 s`) allowing the user to disarm before activating the siren.
- **`triggered`**: Activates `OUT1` (siren/strobe) up to `max_siren_s` (default `180 s`), after which the siren automatically cuts off while keeping the panel state `triggered` until disarmed.

## HTTP & WebSocket API

- `GET /api/v1/state` (requires `Authorization: Bearer <token>`): Returns JSON with `device_id`, `status`, `siren_active`, `aux_active`, `tamper`, `exit_delay_s`, `entry_delay_s`, `max_siren_s`, `uptime_s`, and an 8-element `zones` array (`id`, `name`, `nc`, `debounce_ms`, `bypassed`, `triggered`, `trip_count`).
- `POST /api/v1/command` (requires `Authorization: Bearer <token>`): Accepts JSON commands:
  - `{"action": "disarm" | "arm_home" | "arm_away" | "trigger"}`
  - `{"siren": true | false}` / `{"aux": true | false}`
  - `{"zone_id": 1..8, "bypassed": true | false, "nc": true | false, "debounce_ms": 50}`
  - `{"exit_delay_s": 30, "entry_delay_s": 20, "max_siren_s": 180}`
- `WSS /ws/device?id=<device_id>&token=<token>`: Optional outbound TLS WebSocket to `cavet-cloud`.
