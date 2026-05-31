# Author: mehmet bilgehan tosun 2026
#
# Permission is hereby granted, free of charge, to any person obtaining a copy
# of this software and associated documentation files (the "Software"), to deal
# in the Software without restriction, including without limitation the rights
# to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
# copies of the Software, and to permit persons to whom the Software is
# furnished to do so, subject to the following conditions:
#
# The above copyright notice and this permission notice shall be included in all
# copies or substantial portions of the Software.
#
# THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
# IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
# FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
# AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
# LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
# OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
# SOFTWARE.

import binascii
import math
import socket
import struct
import threading
import time
import tkinter as tk
from tkinter import ttk

SERVER_ID = 0x12345678
STICK_CENTER = 128
ANALOG_PRESSED = 255
BUTTON_HOLD_S = 2.0

DSU_SHARE = 0x01
DSU_OPTIONS = 0x08
DSU_DPAD_UP = 0x10
DSU_DPAD_RIGHT = 0x20
DSU_DPAD_DOWN = 0x40
DSU_DPAD_LEFT = 0x80
DSU_SQUARE = 0x10
DSU_CROSS = 0x20
DSU_CIRCLE = 0x40
DSU_TRIANGLE = 0x80

BUTTON_CYCLE = [
    ("1 / Triangle", 0, DSU_TRIANGLE, 0),
    ("2 / Circle", 0, DSU_CIRCLE, 0),
    ("B / Square", 0, DSU_SQUARE, 0),
    ("A / Cross", 0, DSU_CROSS, 0),
    ("- / Share", DSU_SHARE, 0, 0),
    ("Home / PS", 0, 0, 1),
    ("D-Pad Left", DSU_DPAD_LEFT, 0, 0),
    ("D-Pad Right", DSU_DPAD_RIGHT, 0, 0),
    ("D-Pad Down", DSU_DPAD_DOWN, 0, 0),
    ("D-Pad Up", DSU_DPAD_UP, 0, 0),
    ("+ / Options", DSU_OPTIONS, 0, 0),
]

BTN1_LABELS = {
    0x80: "D-Pad Left",
    0x40: "D-Pad Down",
    0x20: "D-Pad Right",
    0x10: "D-Pad Up",
    0x08: "Options",
    0x02: "L3",
    0x01: "Share",
}

BTN2_LABELS = {
    0x80: "Triangle",
    0x40: "Circle",
    0x20: "Cross",
    0x10: "Square",
    0x08: "R1",
    0x04: "L1",
    0x02: "R2",
    0x01: "L2",
}

PAD_DATA_FORMAT = "<BBBB6sBBI4B4B12B2B2h2B2hQ3f3f"


def create_packet(msg_type, payload):
    length = 4 + len(payload)
    header = struct.pack("<4sHHII", b"DSUS", 1001, length, 0, SERVER_ID)
    msg_type_bytes = struct.pack("<I", msg_type)
    full_packet = header + msg_type_bytes + payload
    crc = binascii.crc32(full_packet) & 0xFFFFFFFF
    header = struct.pack("<4sHHII", b"DSUS", 1001, length, crc, SERVER_ID)
    return header + msg_type_bytes + payload


def pack_ir_dot(x, y, size):
    x = max(0, min(1023, int(x)))
    y = max(0, min(1023, int(y)))
    size = max(0, min(15, int(size)))
    meta = ((x >> 8) & 0x03) | (((y >> 8) & 0x03) << 2) | ((size & 0x0F) << 4)
    return bytes((x & 0xFF, y & 0xFF, meta))


def make_fake_ir_payload(step):
    cx, cy, radius = 512, 384, 200
    angle = step % 360
    ir_x = cx + (angle * radius) // 360
    ir_y = cy + ((angle * 2) % radius)
    return pack_ir_dot(ir_x, ir_y, 8) + pack_ir_dot(0, 0, 0) * 3


def ir_touch_from_blob(ir_blob):
    x = ir_blob[0] | ((ir_blob[2] & 0x03) << 8)
    y = ir_blob[1] | (((ir_blob[2] >> 2) & 0x03) << 8)
    if x <= 0 and y <= 0:
        return 0, 0, 0, 0
    return 1, 0, x, y


def get_accel_rectangle(step):
    min_g, max_g = -0.7, 0.7
    phase = step % 400

    if phase < 100:
        x = min_g + (phase / 100) * (max_g - min_g)
        y = max_g
    elif phase < 200:
        x = max_g
        y = max_g - ((phase - 100) / 100) * (max_g - min_g)
    elif phase < 300:
        x = max_g - ((phase - 200) / 100) * (max_g - min_g)
        y = min_g
    else:
        x = min_g
        y = min_g + ((phase - 300) / 100) * (max_g - min_g)

    return x, y, 1.0


def get_gyro_rectangle(step):
    rate = 90.0
    phase = step % 400
    gx = gy = gz = 0.0

    if phase < 100:
        gy = rate
    elif phase < 200:
        gx = -rate
    elif phase < 300:
        gy = -rate
    else:
        gx = rate

    return gx, gy, gz


def apply_analog_buttons(btn1, btn2):
    ad = [0] * 8
    if btn1 & 0x80:
        ad[0] = ANALOG_PRESSED
    if btn1 & 0x40:
        ad[1] = ANALOG_PRESSED
    if btn1 & 0x20:
        ad[2] = ANALOG_PRESSED
    if btn1 & 0x10:
        ad[3] = ANALOG_PRESSED
    if btn2 & 0x10:
        ad[4] = ANALOG_PRESSED
    if btn2 & 0x20:
        ad[5] = ANALOG_PRESSED
    if btn2 & 0x40:
        ad[6] = ANALOG_PRESSED
    if btn2 & 0x80:
        ad[7] = ANALOG_PRESSED
    return ad


def build_pad_payload(step, packet_count, btn1, btn2, home, touch):
    ax, ay, az = get_accel_rectangle(step)
    gx, gy, gz = get_gyro_rectangle(step)
    ir_blob = make_fake_ir_payload(step)
    t1_active, t1_id, t1_x, t1_y = ir_touch_from_blob(ir_blob)
    ad = apply_analog_buttons(btn1, btn2)
    mac = bytes((0, 0, 0, 0, 0, 1))
    timestamp = int(time.time() * 1_000_000)

    return struct.pack(
        PAD_DATA_FORMAT,
        0,
        2,
        2,
        2,
        mac,
        5,
        1,
        packet_count,
        btn1,
        btn2,
        home,
        touch,
        STICK_CENTER,
        STICK_CENTER,
        STICK_CENTER,
        STICK_CENTER,
        ad[0],
        ad[1],
        ad[2],
        ad[3],
        ad[4],
        ad[5],
        ad[6],
        ad[7],
        0,
        0,
        0,
        0,
        t1_active,
        t1_id,
        t1_x,
        t1_y,
        0,
        0,
        0,
        0,
        timestamp,
        ax,
        ay,
        az,
        gx,
        gy,
        gz,
    )


def send_port_info(sock, addr, slot):
    payload = bytearray(12)
    payload[0] = slot
    if slot == 0:
        payload[1] = 2
        payload[2] = 2
        payload[3] = 2
        payload[9] = 1
        payload[10] = 5
    sock.sendto(create_packet(0x100001, bytes(payload)), addr)


class LiveDSUServer:
    def __init__(self):
        self.sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.sock.bind(("0.0.0.0", 26760))
        self.sock.settimeout(0.01)
        self.client_addr = None
        self.packet_count = 0
        self.step = 0
        self.running = True
        self.auto_cycle = True
        self.cycle_index = 0
        self.cycle_phase_start = time.monotonic()
        _, self.btn1, self.btn2, self.home = BUTTON_CYCLE[0]
        self.touch = 0

    def advance_cycle_if_needed(self):
        if not self.auto_cycle:
            return
        now = time.monotonic()
        if now - self.cycle_phase_start < BUTTON_HOLD_S:
            return
        self.cycle_phase_start = now
        self.cycle_index = (self.cycle_index + 1) % len(BUTTON_CYCLE)
        _, self.btn1, self.btn2, self.home = BUTTON_CYCLE[self.cycle_index]
        self.touch = 0

    def current_button_label(self):
        if self.auto_cycle:
            return BUTTON_CYCLE[self.cycle_index][0]
        parts = []
        for bit, name in BTN1_LABELS.items():
            if self.btn1 & bit:
                parts.append(name)
        for bit, name in BTN2_LABELS.items():
            if self.btn2 & bit:
                parts.append(name)
        if self.home:
            parts.append("Home/PS")
        if self.touch:
            parts.append("Touch")
        return ", ".join(parts) if parts else "none"

    def handle_packets(self):
        while self.running:
            try:
                data, addr = self.sock.recvfrom(1024)
                if len(data) >= 20:
                    msg_type = struct.unpack("<I", data[16:20])[0]
                    if msg_type == 0x100000:
                        self.sock.sendto(create_packet(0x100000, struct.pack("<H", 1001)), addr)
                    elif msg_type == 0x100001:
                        if len(data) >= 24:
                            slot_count = struct.unpack("<I", data[20:24])[0]
                            if slot_count == 0 or slot_count > 4:
                                slot_count = 4
                            for i in range(slot_count):
                                if len(data) < 24 + i + 1:
                                    break
                                send_port_info(self.sock, addr, data[24 + i])
                        else:
                            send_port_info(self.sock, addr, 0)
                    elif msg_type == 0x100002:
                        self.client_addr = addr
            except socket.timeout:
                pass

            if self.client_addr:
                self.advance_cycle_if_needed()
                payload = build_pad_payload(
                    self.step,
                    self.packet_count,
                    self.btn1,
                    self.btn2,
                    self.home,
                    self.touch,
                )
                self.sock.sendto(create_packet(0x100002, payload), self.client_addr)
                self.packet_count += 1
                self.step += 1

            time.sleep(0.01)

    def set_auto_cycle(self, enabled):
        self.auto_cycle = enabled
        if enabled:
            self.cycle_index = 0
            self.cycle_phase_start = time.monotonic()
            _, self.btn1, self.btn2, self.home = BUTTON_CYCLE[0]
            self.touch = 0

    def update_states(self, btn1, btn2, home, touch):
        self.btn1 = btn1
        self.btn2 = btn2
        self.home = 1 if home else 0
        self.touch = 1 if touch else 0

    def stop(self):
        self.running = False
        self.sock.close()


class LiveMappingGUI:
    def __init__(self, root):
        self.root = root
        self.root.title("MINI-MOTE DSU Simulator")
        self.root.geometry("720x620")

        self.server = LiveDSUServer()
        self.server_thread = threading.Thread(target=self.server.handle_packets, daemon=True)
        self.server_thread.start()

        self.bits_btn1 = {f"0x{1 << i:02X}": tk.BooleanVar(value=False) for i in range(8)}
        self.bits_btn2 = {f"0x{1 << i:02X}": tk.BooleanVar(value=False) for i in range(8)}
        self.home_var = tk.BooleanVar(value=False)
        self.touch_var = tk.BooleanVar(value=False)
        self.auto_cycle_var = tk.BooleanVar(value=True)

        self.build_ui()

    def build_ui(self):
        main_frame = ttk.Frame(self.root, padding=10)
        main_frame.pack(fill="both", expand=True)

        hint = ttk.Label(
            main_frame,
            text=(
                "Dolphin: Alternate Input Sources → 127.0.0.1:26760, description ESP32\n"
                "Load profile mini_mote from configs/dolphin/ (Device = DSUClient/0/ESP32)"
            ),
            wraplength=680,
        )
        hint.pack(anchor="w", pady=(0, 8))

        mode_frame = ttk.LabelFrame(main_frame, text="Button source", padding=8)
        mode_frame.pack(fill="x", pady=(0, 8))
        ttk.Checkbutton(
            mode_frame,
            text="Automatic button cycle (2 s, matches ESP firmware)",
            variable=self.auto_cycle_var,
            command=self.on_auto_cycle_toggle,
        ).pack(anchor="w")

        grid_frame = ttk.Frame(main_frame)
        grid_frame.pack(fill="both", expand=True)

        self.create_bit_column(grid_frame, "btn1 (D-Pad / Share / …)", self.bits_btn1, 0)
        self.create_bit_column(grid_frame, "btn2 (Cross / Square / …)", self.bits_btn2, 1)

        extras = ttk.Frame(grid_frame, padding=5)
        extras.grid(row=0, column=2, padx=5, pady=5, sticky="nsew")
        ttk.Checkbutton(extras, text="Home / PS", variable=self.home_var, command=self.transmit_current_state).pack(
            anchor="w", pady=2
        )
        ttk.Checkbutton(extras, text="Touch", variable=self.touch_var, command=self.transmit_current_state).pack(
            anchor="w", pady=2
        )

        self.status_label = ttk.Label(main_frame, text="Waiting for Dolphin…", font=("Arial", 10, "italic"))
        self.status_label.pack(pady=10)

        self.motion_label = ttk.Label(main_frame, text="", font=("Arial", 9))
        self.motion_label.pack(pady=(0, 8))

        ttk.Button(main_frame, text="Exit & Close Server", command=self.close).pack(pady=5)

        self.refresh_status()

    def create_bit_column(self, parent, title, var_dict, col_idx):
        frame = ttk.LabelFrame(parent, text=title, padding=5)
        frame.grid(row=0, column=col_idx, padx=5, pady=5, sticky="nsew")
        parent.columnconfigure(col_idx, weight=1)

        sorted_keys = sorted(var_dict.keys(), key=lambda x: int(x, 16))
        for idx, key in enumerate(sorted_keys):
            bit = int(key, 16)
            label = key
            if col_idx == 0 and bit in BTN1_LABELS:
                label = f"{key} {BTN1_LABELS[bit]}"
            elif col_idx == 1 and bit in BTN2_LABELS:
                label = f"{key} {BTN2_LABELS[bit]}"
            cb = ttk.Checkbutton(
                frame,
                text=label,
                variable=var_dict[key],
                command=self.transmit_current_state,
            )
            cb.grid(row=idx, column=0, sticky="w", padx=2, pady=2)

    def on_auto_cycle_toggle(self):
        self.server.set_auto_cycle(self.auto_cycle_var.get())
        if not self.auto_cycle_var.get():
            self.transmit_current_state()

    def transmit_current_state(self):
        if self.auto_cycle_var.get():
            return
        btn1 = sum(int(k, 16) for k, v in self.bits_btn1.items() if v.get())
        btn2 = sum(int(k, 16) for k, v in self.bits_btn2.items() if v.get())
        self.server.update_states(btn1, btn2, self.home_var.get(), self.touch_var.get())

    def refresh_status(self):
        if self.server.client_addr:
            status = (
                f"Streaming → {self.server.client_addr[0]}:{self.server.client_addr[1]} | "
                f"packets {self.server.packet_count} | button: {self.server.current_button_label()}"
            )
        else:
            status = f"Listening on 0.0.0.0:26760 | packets {self.server.packet_count}"

        ax, ay, _ = get_accel_rectangle(self.server.step)
        gx, gy, gz = get_gyro_rectangle(self.server.step)
        ir = make_fake_ir_payload(self.server.step)
        t1_active, _, t1_x, t1_y = ir_touch_from_blob(ir)

        self.status_label.config(text=status)
        self.motion_label.config(
            text=(
                f"accel ({ax:+.2f}, {ay:+.2f}, +1.00) g  |  "
                f"gyro ({gx:+.0f}, {gy:+.0f}, {gz:+.0f}) deg/s  |  "
                f"IR touch active={t1_active} pos=({t1_x}, {t1_y})"
            )
        )
        self.root.after(200, self.refresh_status)

    def close(self):
        self.server.stop()
        self.root.quit()


if __name__ == "__main__":
    root = tk.Tk()
    gui = LiveMappingGUI(root)
    root.mainloop()
