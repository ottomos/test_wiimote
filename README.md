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

Dolphin cannot learn the ESP32 IP from a profile — you add the server once. Button/motion/IR mappings can be loaded from a **Wiimote profile** in this repo.

### 1. Add the DSU server (once per PC)

**Options → Controller Settings → Alternate Input Sources**

- Enable **Alternate Input Sources**
- **Add** → `YOUR_ESP32_IP:26760`
- **Description:** `ESP32` (must match the profile if you use `mini_mote.ini`)

Firmware must be running; check serial log for the IP.

### 2. Install the Wiimote profile

Copy one of these into Dolphin’s Wiimote profiles folder:

| File | Use when Device shows |
|------|------------------------|
| `configs/dolphin/mini_mote.ini` | `DSUClient/0/ESP32` |
| `configs/dolphin/mini_mote_slot0.ini` | `DSUClient/0/` (no description suffix) |

**Linux:**

```bash
mkdir -p ~/.local/share/dolphin-emu/Config/Profiles/Wiimote
cp configs/dolphin/mini_mote.ini ~/.local/share/dolphin-emu/Config/Profiles/Wiimote/
```

**Windows:** `%USERPROFILE%\Documents\Dolphin Emulator\Config\Profiles\Wiimote\`  
**macOS:** `~/Library/Application Support/Dolphin/Config/Profiles/Wiimote/`

### 3. Load the profile

**Wii Remote 1 → Emulated Wii Remote → Configure**

- **Extension:** None
- **Profile:** type `mini_mote` (or `mini_mote_slot0`) → **Load**
- **Device:** pick `DSUClient/0/ESP32` (must match the `.ini` you copied)

That applies all button, D-Pad, IR cursor, accelerometer, and gyro mappings — no manual **Detect Input** per field.

### Manual mapping (fallback)

If the profile Device string does not match your DSU client name, edit the `Device = …` line in the `.ini`, or map by hand:

| Wii Remote | DSU input |
|------------|-----------|
| A | Cross |
| B | Square |
| 1 | Triangle |
| 2 | Circle |
| − | Share |
| + | Options |
| Home | PS |
| D-Pad | Pad N / S / W / E |
| IR pointer | Cursor X± / Y± |
| Motion | Accel … / Gyro … |

See `src/DSU_Dolphin_Wiimote.md` for more detail.

## Python simulator

Matches the ESP firmware packet layout (80-byte DSU pad data, motion, IR touch, 2 s button cycle):

```bash
python src/test_gui_dsu.py
```

**Test with `mini_mote.ini` on the same PC:**

1. Run the script (listens on `0.0.0.0:26760`).
2. Dolphin → **Alternate Input Sources** → Add **`127.0.0.1:26760`**, description **`ESP32`**.
3. Copy `configs/dolphin/mini_mote.ini` into Dolphin’s Wiimote profiles folder → **Load** profile `mini_mote`.
4. **Device:** `DSUClient/0/ESP32`.

Uncheck **Automatic button cycle** in the GUI to map individual bits manually (diagnostic mode).

## Design notes

- Application code avoids heap allocation (`new`, `malloc`, `std::vector`, …)
- Fixed-size containers via [ETL](https://www.etlcpp.com/)
- FreeRTOS static task/timer APIs where we create tasks
- DSU task uses a large static stack (lwIP `sendto` is stack-heavy)

See `AGENTS.md` for contributor conventions.

## License

MIT — see [LICENSE](LICENSE).  
Copyright (c) 2026 mehmet bilgehan tosun
