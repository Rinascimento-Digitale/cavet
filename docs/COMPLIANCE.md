# Cavet Compliance & Security Checklist (EU CE / RED / CRA)

## 1. Electrical Safety (LVD 2014/35/EU & SELV)

- Cavet operates strictly on **SELV (Safety Extra-Low Voltage) 5–24V DC** (nominal 12V DC from an existing certified alarm panel auxiliary rail or USB-C 5V).
- No hazardous mains voltages (230V AC) exist anywhere on the Cavet PCB.
- Input surge and fault protection:
  - `500 mA` resettable PTC polyfuse (`F1`) on the 12V input rail.
  - `SMBJ18A` TVS diode (`D1`) clamping transients on the panel auxiliary bus.
  - `LTV-847` quad optocouplers (5 kVrms isolation) separating field sensor wiring from the 3.3V MCU logic domain.
  - `TLP222A` PhotoMOS solid-state relays (2.5 kVrms isolation) with `10 kΩ` hardware pull-downs ensuring outputs stay open-circuit on MCU reset.

## 2. Radio Equipment Directive (RED 2014/53/EU & EN 18031-1)

- **Radio Module:** Uses the pre-certified `ESP32-C6-MINI-1-N4` module (CE / FCC / IC modular certification for 2.4 GHz Wi-Fi 6).
- **Minimal Attack Surface:** Bluetooth / BLE is explicitly disabled at boot (`btStop()`).
- **Mandatory Authentication (EN 18031-1):**
  - Both `GET /api/v1/state` and `POST /api/v1/command` require a non-empty `Authorization: Bearer <token>` header. Unauthenticated requests return `401 Unauthorized`.
  - Default credentials must be changed on provisioning; production cloud deployment (`cavet-cloud`) refuses to start without `CAVET_TOKEN` unless `CAVET_ALLOW_INSECURE_DEV=true` is explicitly set for local testing.
- **Encrypted Cloud Uplink:** Outbound cloud connection uses TLS (`WSS` over port 443) only.

## 3. EU Cyber Resilience Act (CRA) Readiness

- **Local-First Operation:** Core alarm monitoring and Home Assistant integration work 100% offline on the local LAN with zero mandatory cloud dependency.
- **Open-Source Transparency:** Full hardware schematics/BOM (CERN-OHL-S-2.0) and firmware/cloud/integration source code (Apache-2.0) are publicly auditable.
- **Fail-Safe Behavior:** Automatic siren cutoff (`max_siren_s`, default `180 s`) prevents nuisance noise violations even if network connectivity is lost while triggered.
- **No Telemetry / No Tracking:** Firmware sends zero analytics or third-party telemetry.
