# test_wiimote (MINI-MOTE)

ESP32-C3 firmware that runs a **DSU (Cemuhook UDP) server** on WiFi, emulating a Wii Remote for [Dolphin](https://dolphin-emu.org/). Python reference tools live under `src/` for packet format and desktop testing.

**Target board:** ESP32-C3 DevKitM-1 (onboard LED on GPIO8)  
**Toolchain:** [ESP-IDF v6](https://docs.espressif.com/projects/esp-idf/) — project root is `ESP/`

## Features

- DSU server on UDP port **26760**
- Fake **accelerometer** (rectangle pattern) and **gyroscope** (deg/s)
- Fake **IR dot** (moving position via DSU touch/cursor fields)
- Fake **button cycle** (one Wiimote button every 2 s, for Dolphin mapping tests)
- Status **LED blink** on GPIO8

Real GPIO buttons and I2C sensors (BNO080, IR camera) are planned; modules are split so hardware can replace the fake sources later.

## Project layout

```
ESP/
  main/                 Firmware (C++)
    wifi_service.*      WiFi STA connect
    sensor_service.*    Aggregates motion, IR, buttons
    dsu_service.*       DSU UDP server task
    motion.*            Accelerometer + gyro
    ir.*                IR camera payload
    buttons.*           Button state (fake cycle → GPIO later)
    blink.*             Onboard LED
    wifi_pass.h         Your credentials (gitignored)
  components/etl/       Embedded Template Library (header-only)
src/
  test_gui_dsu.py       Python DSU server + button bit diagnostic GUI
  DSU_Dolphin_Wiimote.md  Notes on Dolphin mapping
```

## Prerequisites

- ESP-IDF v6.x installed and export script sourced
- USB connection to the ESP32-C3 (`/dev/ttyACM0` on Linux, adjust as needed)

## WiFi credentials

```bash
cp ESP/main/wifi_pass.h.example ESP/main/wifi_pass.h
# Edit wifi_pass.h with your SSID and password
```

`wifi_pass.h` is gitignored — never commit it.

## Build and flash

```bash
. ~/.espressif/tools/activate_idf_v6.0.1.sh   # or your IDF export script
cd ESP
idf.py build
idf.py -p /dev/ttyACM0 flash monitor
```

In Cursor/VS Code, use the workspace build task (`Ctrl+Shift+B`) if configured.

On boot, serial log shows the device IP. Dolphin must use **that IP**, not `127.0.0.1`.

## Dolphin setup

1. **Options → Controller Settings → Alternate Input Sources**
   - Enable, add **ESP32 IP:26760**
2. **Wii Remote 1** → **Emulated Wii Remote** → **Configure**
   - **Device:** `DSUClient/0/...`
   - **Extension:** None
3. Map inputs from the DSU client:

| Wii Remote | DSU input |
|------------|-----------|
| A | Cross |
| B | Square |
| 1 | Triangle |
| 2 | Circle |
| − | Share |
| + | Options |
| Home | PS |
| D-Pad Up/Down/Left/Right | Pad N / S / W / E |
| IR pointer | Cursor X± / Y± |
| Motion | Accel Up/Down/…, Gyro Pitch/Roll/Yaw |

Fake buttons cycle every **2 seconds** — use **Detect Input** and wait, or watch the red highlight in the DSU input list.

See `src/DSU_Dolphin_Wiimote.md` for more detail.

## Python reference

```bash
python src/test_gui_dsu.py
```

Runs a local DSU server on port 26760 with a GUI to inspect button bitmasks. Useful before flashing firmware or when debugging packet layout.

## Design notes

- Application code avoids heap allocation (`new`, `malloc`, `std::vector`, …)
- Fixed-size containers via [ETL](https://www.etlcpp.com/)
- FreeRTOS static task/timer APIs where we create tasks
- DSU task uses a large static stack (lwIP `sendto` is stack-heavy)

See `AGENTS.md` for contributor conventions.

## License

MIT — see [LICENSE](LICENSE).  
Copyright (c) 2026 mehmet bilgehan tosun
