# DSU Wiimote Emulation for Dolphin

## Overview
This workspace contains a lightweight DSU server that sends Wiimote motion data to Dolphin using the Dolphin DSU protocol.

Files:
- `test1_python.py` — working DSU server for accelerometer data only.
- `test1_python_ir.py` — extended server that also sends a fake IR point.

## What the scripts do

### `test1_python.py`
- Binds UDP on `127.0.0.1:26760`
- Accepts Dolphin DSU handshake packets
- Replies to handshake (`0x100000`) and info (`0x100001`) packets
- Streams `0x100002` motion payloads to Dolphin
- Sends accelerometer data in a repeating rectangle pattern

### `test1_python_ir.py`
- Copies the same DSU server behavior
- Adds a fake IR point inside the DSU controller data packet
- Sends the IR point as a moving dot in the existing IR byte block
- Sends the same accelerometer motion data as the original script

## Why Dolphin showed data but no visible pointer
Dolphin’s input UI was showing the DSU "Point" device values.
Those `Pad W`, `Pad S`, `Pad E`, `Pad N` values are directional outputs from the point/IR device, not raw X/Y coordinates.

If the IR payload is malformed or not in the expected packet slot, Dolphin may still receive the DSU stream but not show a valid IR pointer.

## Button observation
The current DSU server now cycles one button at a time. Each button press is sent for a short interval and then the next button is pressed.

To observe button presses in Dolphin:
1. Open `Controllers` -> `Wiimote 1` -> `Configure`.
2. Select the button field you want to test (for example `A`, `B`, `1`, `2`, `-`, `+`, `Home`).
3. Press `Detect Input` or click the button mapping box.
4. Watch the input dialog for the pressed button to light up or show a red value.

The red highlight in the config window indicates Dolphin is receiving the DSU button signal.

## DSU packet basics
Each DSU packet from the Python server is built like this:
1. `DSUS` magic header
2. A protocol version or port code (`1001`)
3. Packet length
4. CRC32 checksum
5. Server ID
6. Message type (`0x100000`, `0x100001`, `0x100002`)
7. Payload data

### Packet types
- `0x100000`: initial handshake / connect
- `0x100001`: device info reply
- `0x100002`: controller data stream

## How the data is structured
The payload for `0x100002` includes:
- connection flags
- packet counter
- button and analog state
- accelerometer values
- gyro values
- IR point values

The fake IR data is packed into the same 12-byte field that Dolphin expects for IR objects.

## Running the server
From the workspace folder:
```powershell
python .\test1_python_ir.py
```

Then start Dolphin and set the Wiimote device to use DSU input on `localhost`.

## Notes
- `test1_python.py` is a good reference if you only need accelerometer motion.
- `test1_python_ir.py` is the version to use when you want a fake IR point too.
- Both scripts are valid Python and have been syntax-checked.

## Troubleshooting
- If Dolphin does not connect, check that it is configured to use DSU on `127.0.0.1:26760`.
- If Dolphin receives packets but the IR pointer is not visible, the IR data may still be mapped incorrectly in Dolphin’s input configuration.
- The red values shown in the Dolphin input dialog are live point axis strengths, not button presses.

## Recommended next step
1. Start `test1_python_ir.py`
2. Open Dolphin and enable DSU remote Wiimote
3. In Dolphin input config, map the IR object X and Y fields instead of directional axes
4. Watch the virtual pointer move in a circular path
