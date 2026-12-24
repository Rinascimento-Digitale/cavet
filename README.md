# Cavet

**Open-hardware, local-first Wi-Fi retrofit board for legacy wired alarm panels and sensors.**

Part of the **Limen** home-retrofit family under Rinascimento Digitale, Cavet (*caveo* · guards/warns) turns existing wired intrusion alarm installations — Bentel, Elkron, Tecnoalarm, Paradox, DSC, and any standard 12V DC NC/NO wired panel — into a local, battery-free smart security system integrated with **Home Assistant** and **Alarmo**. It reads **8 optoisolated wired zones** (PIR motion detectors, magnetic door/window contacts, glass-break sensors, 24 h tamper loops) and drives **2 galvanically isolated outputs** (siren/strobe trigger and auxiliary/keyswitch arm) directly from the existing alarm panel's 12V DC auxiliary rail.

Each Cavet board works in **three modes** out of the box:
1. **Local / Home Assistant** — Zero cloud, zero MQTT broker required. Discovered automatically via mDNS (`_cavet._tcp.local.`) with mandatory per-device Bearer token authentication.
2. **Autonomous Open-Source Cloud** — Connects over TLS (port 443) to your own self-hosted `docker compose` instance or a community Cavet Cloud.
3. **Hybrid** — Local LAN control for Home Assistant + remote arm/disarm and zone monitoring at the same time.

> **Electrical Safety Notice:** Cavet operates strictly on **SELV 12V DC** (5–24V DC input) from the alarm panel's low-voltage auxiliary rail or USB-C 5V. **Never** connect Cavet terminals directly to 230V AC mains or to the panel's primary AC transformer winding. Always verify the siren output current rating before driving a high-current exterior sounder directly (use an external 12V relay for sounders exceeding 400 mA).

> **Disclaimer:** Cavet is an independent open-hardware project and is not affiliated with, endorsed by, or manufactured by Bentel, Elkron, Tecnoalarm, Paradox, DSC, or any other alarm manufacturer. Brand names are used solely to indicate compatibility.

## Repository Layout

- [`hardware/`](hardware/) — Prototype BOM, ESP32-C6 8-zone optoisolated PCB v1 specifications (`68 × 38 mm`), schematic notes, JLCPCB BOM, and 3D-printable enclosure (`72 × 42 × 18 mm`).
- [`firmware/`](firmware/) — Modular C++17 firmware (`AlarmController` 8-zone debounced NC/NO state machine with entry/exit delays, bypass support, automatic siren timeout safety cutoff, and native Unity unit tests).
- [`cloud/`](cloud/) — Lightweight, self-hostable open-source cloud server (Go) + embedded mobile-first alarm PWA + `docker-compose.yml`.
- [`ha-integration/`](ha-integration/) — Local Home Assistant custom integration with mDNS auto-discovery and native `alarm_control_panel`, `binary_sensor` (8 zones + tamper), and `switch` (siren / aux outputs) entities.
- [`docs/`](docs/) — System architecture, alarm panel wiring guide (`WIRING_GUIDE.md` covering NC/NO loops, EOL resistors, parallel vs replacement wiring), and EU CE / RED EN 18031-1 / CRA compliance checklist.

## Quickstart

### 1. Run the Open-Source Cloud locally
```bash
cd cloud
CAVET_ALLOW_INSECURE_DEV=true go run ./cmd/cavet-cloud
# Open http://localhost:8080
```
Or with Docker:
```bash
cd cloud
docker compose up -d
```

### 2. Run Firmware Unit Tests (no hardware required)
```bash
cd firmware
pio test -e native
```

### 3. Build the Wired Alarm Retrofit Prototype
See [`hardware/PROTOTYPE_BOM.md`](hardware/PROTOTYPE_BOM.md) and [`docs/WIRING_GUIDE.md`](docs/WIRING_GUIDE.md).

## License

- Software (`firmware/`, `cloud/`, `ha-integration/`): **Apache-2.0**
- Hardware (`hardware/`): **CERN-OHL-S v2** (Strongly Reciprocal Open Hardware License)
