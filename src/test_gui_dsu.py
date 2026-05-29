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

import tkinter as tk
from tkinter import ttk
import math
import socket
import struct
import binascii
import time
import threading


def create_packet(msg_type, payload):
    length = 4 + len(payload)
    server_id = 0x12345678
    header = struct.pack('<4sHHII', b'DSUS', 1001, length, 0, server_id)
    msg_type_bytes = struct.pack('<I', msg_type)
    full_packet = header + msg_type_bytes + payload

    crc = binascii.crc32(full_packet) & 0xFFFFFFFF
    header = struct.pack('<4sHHII', b'DSUS', 1001, length, crc, server_id)
    return header + msg_type_bytes + payload


def pack_ir_dot(x, y, size):
    x = max(0, min(1023, int(x)))
    y = max(0, min(1023, int(y)))
    size = max(0, min(15, int(size)))
    return struct.pack('<BBB', x & 0xFF, y & 0xFF, ((x >> 8) & 0x03) | (((y >> 8) & 0x03) << 2) | ((size & 0x0F) << 4))


def make_fake_ir_payload(step):
    angle = (step % 360) * math.pi / 180.0
    radius = 200
    cx, cy = 512, 384
    ir_x = cx + math.cos(angle) * radius
    ir_y = cy + math.sin(angle) * radius
    size = 8

    point1 = pack_ir_dot(ir_x, ir_y, size)
    point2 = pack_ir_dot(0, 0, 0)
    point3 = pack_ir_dot(0, 0, 0)
    point4 = pack_ir_dot(0, 0, 0)
    return point1 + point2 + point3 + point4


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

    return x, y


class LiveDSUServer:
    def __init__(self):
        self.sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.sock.bind(('0.0.0.0', 26760))
        self.sock.settimeout(0.01)
        self.client_addr = None
        self.packet_count = 0
        self.step = 0
        self.running = True
        
        # Safe defaults for active packet state
        self.btn1 = 0
        self.btn2 = 0
        self.home = 0
        self.touch = 0

    def handle_packets(self):
        while self.running:
            try:
                data, addr = self.sock.recvfrom(1024)
                if len(data) >= 20:
                    _, _, _, _, _, msg_type = struct.unpack('<4sHHIII', data[:20])
                    if msg_type == 0x100000:
                        self.sock.sendto(create_packet(0x100000, struct.pack('<H', 1001)), addr)
                    elif msg_type == 0x100001:
                        info = struct.pack('<BBBB6sBB', 0, 2, 2, 1, b'\x00\x00\x00\x00\x00\x01', 5, 0)
                        self.sock.sendto(create_packet(0x100001, info), addr)
                    elif msg_type == 0x100002:
                        self.client_addr = addr
            except socket.timeout:
                pass

            if self.client_addr:
                ax, ay = get_accel_rectangle(self.step)
                
                prefix = struct.pack('<BBBB6sB', 0, 2, 2, 1, b'\x00\x00\x00\x00\x00\x01', 5)
                connected = 1
                left_x, left_y, right_x, right_y = 128, 128, 128, 128
                touch1, touch2 = b'\x00' * 6, b'\x00' * 6
                timestamp = int(time.time() * 1000000)
                
                accel = [ax, ay, 1.0]
                gyro = [0.0, 0.0, 0.0]
                ir_payload = make_fake_ir_payload(self.step)

                payload = prefix + struct.pack(
                    '<BI8B12s6s6sQ3f3f',
                    connected, self.packet_count,
                    self.btn1, self.btn2, self.home, self.touch, left_x, left_y, right_x, right_y,
                    ir_payload, touch1, touch2,
                    timestamp,
                    accel[0], accel[1], accel[2],
                    gyro[0], gyro[1], gyro[2]
                )
                
                self.sock.sendto(create_packet(0x100002, payload), self.client_addr)
                self.packet_count += 1
                self.step += 1

            time.sleep(0.01)

    def update_states(self, btn1, btn2, home, touch):
        self.btn1 = btn1
        self.btn2 = btn2
        self.home = home
        self.touch = touch

    def stop(self):
        self.running = False
        self.sock.close()


class LiveMappingGUI:
    def __init__(self, root):
        self.root = root
        self.root.title("DSU Mapping Diagnostic Tool")
        self.root.geometry("600x550")
        
        self.server = LiveDSUServer()
        self.server_thread = threading.Thread(target=self.server.handle_packets, daemon=True)
        self.server_thread.start()

        # Generate structural trackers for variables
        self.bits_btn1 = {f"0x{1<<i:02X}": tk.BooleanVar(value=False) for i in range(8)}
        self.bits_btn2 = {f"0x{1<<i:02X}": tk.BooleanVar(value=False) for i in range(8)}
        self.bits_home = {f"0x{1<<i:02X}": tk.BooleanVar(value=False) for i in range(8)}
        self.bits_touch = {f"0x{1<<i:02X}": tk.BooleanVar(value=False) for i in range(8)}

        self.build_ui()

    def build_ui(self):
        main_frame = ttk.Frame(self.root, padding=10)
        main_frame.pack(fill="both", expand=True)

        # Container for layout maps
        grid_frame = ttk.Frame(main_frame)
        grid_frame.pack(fill="both", expand=True)

        self.create_bit_column(grid_frame, "btn1 Bits", self.bits_btn1, 0)
        self.create_bit_column(grid_frame, "btn2 Bits", self.bits_btn2, 1)
        self.create_bit_column(grid_frame, "home Bits", self.bits_home, 2)
        self.create_bit_column(grid_frame, "touch Bits", self.bits_touch, 3)

        # Control Info & Active status
        self.status_label = ttk.Label(main_frame, text="Waiting for Dolphin Client connection...", font=("Arial", 10, "italic"))
        self.status_label.pack(pady=10)

        close_btn = ttk.Button(main_frame, text="Exit & Close Server", command=self.close)
        close_btn.pack(pady=5)

        self.refresh_status()

    def create_bit_column(self, parent, title, var_dict, col_idx):
        frame = ttk.LabelFrame(parent, text=title, padding=5)
        frame.grid(row=0, column=col_idx, padx=5, pady=5, sticky="nsew")
        parent.columnconfigure(col_idx, weight=1)

        # Keep hexadecimal alignment numerical order
        sorted_keys = sorted(var_dict.keys(), key=lambda x: int(x, 16))
        for idx, key in enumerate(sorted_keys):
            cb = ttk.Checkbutton(
                frame, 
                text=key, 
                variable=var_dict[key], 
                command=self.transmit_current_state
            )
            cb.grid(row=idx, column=0, sticky="w", padx=2, pady=2)

    def transmit_current_state(self):
        # Translate checkboxes to specific complete bytes
        btn1 = sum(int(k, 16) for k, v in self.bits_btn1.items() if v.get())
        btn2 = sum(int(k, 16) for k, v in self.bits_btn2.items() if v.get())
        home = sum(int(k, 16) for k, v in self.bits_home.items() if v.get())
        touch = sum(int(k, 16) for k, v in self.bits_touch.items() if v.get())
        
        self.server.update_states(btn1, btn2, home, touch)

    def refresh_status(self):
        if self.server.client_addr:
            status = f"Streaming Activity -> Client: {self.server.client_addr} | Sent: {self.server.packet_count}"
        else:
            status = f"Listening on port 26760... | Sent: {self.server.packet_count}"
        
        self.status_label.config(text=status)
        self.root.after(200, self.refresh_status)

    def close(self):
        self.server.stop()
        self.root.quit()


if __name__ == '__main__':
    root = tk.Tk()
    gui = LiveMappingGUI(root)
    root.mainloop()