/*
 * Author: mehmet bilgehan tosun 2026
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */

#include "dsu_service.hpp"

#include "sensor_service.hpp"

#include "esp_crc.h"
#include "esp_log.h"
#include "esp_task_wdt.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lwip/sockets.h"

#include <cstring>

namespace {

constexpr uint16_t kDsuPort = 26760;
constexpr uint32_t kServerId = 0x12345678;
constexpr uint32_t kMsgHandshake = 0x100000;
constexpr uint32_t kMsgInfo = 0x100001;
constexpr uint32_t kMsgData = 0x100002;
constexpr size_t kMaxPacketSize = 128;
constexpr size_t kPadDataSize = 80;
constexpr uint32_t kDsuStackWords = 8192;
constexpr uint8_t kAnalogPressed = 255;
constexpr uint8_t kStickCenter = 128;

static const char *TAG = "dsu_service";

struct __attribute__((packed)) DsuPadData {
    uint8_t pad_id;
    uint8_t pad_state;
    uint8_t model;
    uint8_t connection_type;
    uint8_t mac[6];
    uint8_t battery;
    uint8_t active;
    uint32_t packet_counter;
    uint8_t btn1;
    uint8_t btn2;
    uint8_t home;
    uint8_t touch_btn;
    uint8_t lx;
    uint8_t ly;
    uint8_t rx;
    uint8_t ry;
    uint8_t ad_left;
    uint8_t ad_down;
    uint8_t ad_right;
    uint8_t ad_up;
    uint8_t ad_square;
    uint8_t ad_cross;
    uint8_t ad_circle;
    uint8_t ad_triangle;
    uint8_t ad_r1;
    uint8_t ad_l1;
    uint8_t ad_r2;
    uint8_t ad_l2;
    uint8_t t1_active;
    uint8_t t1_id;
    int16_t t1_x;
    int16_t t1_y;
    uint8_t t2_active;
    uint8_t t2_id;
    int16_t t2_x;
    int16_t t2_y;
    uint64_t timestamp_us;
    float accel_x;
    float accel_y;
    float accel_z;
    float gyro_pitch;
    float gyro_yaw;
    float gyro_roll;
};

static_assert(sizeof(DsuPadData) == kPadDataSize);

int s_sock = -1;
uint32_t s_packet_count = 0;
bool s_client_connected = false;

sockaddr_in s_client_addr{};
uint8_t s_tx_buf[kMaxPacketSize];
uint8_t s_rx_buf[256];
SensorSnapshot s_sensors{};

StaticTask_t s_dsu_tcb{};
StackType_t s_dsu_stack[kDsuStackWords]{};

void write_u16_le(uint8_t *buf, uint16_t value)
{
    buf[0] = static_cast<uint8_t>(value & 0xFF);
    buf[1] = static_cast<uint8_t>((value >> 8) & 0xFF);
}

void write_u32_le(uint8_t *buf, uint32_t value)
{
    buf[0] = static_cast<uint8_t>(value & 0xFF);
    buf[1] = static_cast<uint8_t>((value >> 8) & 0xFF);
    buf[2] = static_cast<uint8_t>((value >> 16) & 0xFF);
    buf[3] = static_cast<uint8_t>((value >> 24) & 0xFF);
}

size_t build_packet(uint32_t msg_type, const uint8_t *payload, size_t payload_len)
{
    const uint16_t length = static_cast<uint16_t>(4 + payload_len);
    const size_t packet_size = 20 + payload_len;

    if (packet_size > kMaxPacketSize) {
        return 0;
    }

    memcpy(s_tx_buf, "DSUS", 4);
    write_u16_le(s_tx_buf + 4, 1001);
    write_u16_le(s_tx_buf + 6, length);
    write_u32_le(s_tx_buf + 8, 0);
    write_u32_le(s_tx_buf + 12, kServerId);
    write_u32_le(s_tx_buf + 16, msg_type);
    if (payload_len > 0) {
        memcpy(s_tx_buf + 20, payload, payload_len);
    }

    const uint32_t crc = esp_crc32_le(0, s_tx_buf, packet_size);
    write_u32_le(s_tx_buf + 8, crc);
    return packet_size;
}

void send_packet(const sockaddr_in &addr, uint32_t msg_type, const uint8_t *payload,
                 size_t payload_len)
{
    const size_t packet_size = build_packet(msg_type, payload, payload_len);
    if (packet_size == 0) {
        return;
    }

    sendto(s_sock, s_tx_buf, packet_size, 0, reinterpret_cast<const sockaddr *>(&addr),
           sizeof(addr));
}

void send_port_info(const sockaddr_in &addr, uint8_t slot)
{
    uint8_t payload[12]{};
    payload[0] = slot;

    if (slot == 0) {
        payload[1] = 2;
        payload[2] = 2;
        payload[3] = 2;
        payload[9] = 1;
        payload[10] = 5;
    }

    send_packet(addr, kMsgInfo, payload, sizeof(payload));
}

void apply_analog_buttons(DsuPadData &pad)
{
    if (pad.btn1 & 0x80) {
        pad.ad_left = kAnalogPressed;
    }
    if (pad.btn1 & 0x40) {
        pad.ad_down = kAnalogPressed;
    }
    if (pad.btn1 & 0x20) {
        pad.ad_right = kAnalogPressed;
    }
    if (pad.btn1 & 0x10) {
        pad.ad_up = kAnalogPressed;
    }
    if (pad.btn2 & 0x10) {
        pad.ad_square = kAnalogPressed;
    }
    if (pad.btn2 & 0x20) {
        pad.ad_cross = kAnalogPressed;
    }
    if (pad.btn2 & 0x40) {
        pad.ad_circle = kAnalogPressed;
    }
    if (pad.btn2 & 0x80) {
        pad.ad_triangle = kAnalogPressed;
    }
}

void apply_ir_touch(DsuPadData &pad, const etl::array<uint8_t, 12> &ir)
{
    const int x = static_cast<int>(ir[0]) | ((static_cast<int>(ir[2]) & 0x03) << 8);
    const int y = static_cast<int>(ir[1]) | (((static_cast<int>(ir[2]) >> 2) & 0x03) << 8);
    if (x <= 0 && y <= 0) {
        return;
    }

    pad.t1_active = 1;
    pad.t1_id = 0;
    pad.t1_x = static_cast<int16_t>(x);
    pad.t1_y = static_cast<int16_t>(y);
}

void handle_incoming(const uint8_t *data, size_t len, const sockaddr_in &from)
{
    if (len < 20) {
        return;
    }

    uint32_t msg_type = 0;
    memcpy(&msg_type, data + 16, sizeof(msg_type));

    if (msg_type == kMsgHandshake) {
        static const uint8_t payload[] = {0xE9, 0x03};
        send_packet(from, kMsgHandshake, payload, sizeof(payload));
    } else if (msg_type == kMsgInfo) {
        if (len >= 24) {
            uint32_t slot_count = 0;
            memcpy(&slot_count, data + 20, sizeof(slot_count));
            if (slot_count == 0 || slot_count > 4) {
                slot_count = 4;
            }
            for (uint32_t i = 0; i < slot_count; ++i) {
                if (len < 24 + i + 1) {
                    break;
                }
                send_port_info(from, data[24 + i]);
            }
        } else {
            send_port_info(from, 0);
        }
    } else if (msg_type == kMsgData) {
        s_client_addr = from;
        if (!s_client_connected) {
            s_client_connected = true;
            ESP_LOGI(TAG, "client subscribed: %s:%u", inet_ntoa(from.sin_addr),
                     ntohs(from.sin_port));
        }
    }
}

void send_controller_data()
{
    if (!s_client_connected) {
        return;
    }

    DsuPadData pad{};
    pad.pad_id = 0;
    pad.pad_state = 2;
    pad.model = 2;
    pad.connection_type = 2;
    pad.mac[5] = 1;
    pad.battery = 5;
    pad.active = 1;
    pad.packet_counter = s_packet_count;
    pad.btn1 = s_sensors.btn1;
    pad.btn2 = s_sensors.btn2;
    pad.home = s_sensors.home;
    pad.touch_btn = s_sensors.touch;
    pad.lx = kStickCenter;
    pad.ly = kStickCenter;
    pad.rx = kStickCenter;
    pad.ry = kStickCenter;

    apply_analog_buttons(pad);
    apply_ir_touch(pad, s_sensors.ir_data);

    pad.timestamp_us =
        static_cast<uint64_t>(xTaskGetTickCount()) * static_cast<uint64_t>(portTICK_PERIOD_MS) *
        1000ULL;
    pad.accel_x = s_sensors.accel_x;
    pad.accel_y = s_sensors.accel_y;
    pad.accel_z = s_sensors.accel_z;
    pad.gyro_pitch = s_sensors.gyro_x;
    pad.gyro_yaw = s_sensors.gyro_y;
    pad.gyro_roll = s_sensors.gyro_z;

    send_packet(s_client_addr, kMsgData, reinterpret_cast<const uint8_t *>(&pad),
                sizeof(pad));
    ++s_packet_count;
}

void dsu_task(void * /*arg*/)
{
    esp_task_wdt_add(nullptr);

    s_sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (s_sock < 0) {
        ESP_LOGE(TAG, "socket failed");
        vTaskDelete(nullptr);
        return;
    }

    timeval timeout{};
    timeout.tv_sec = 0;
    timeout.tv_usec = 10'000;
    setsockopt(s_sock, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(kDsuPort);

    if (bind(s_sock, reinterpret_cast<sockaddr *>(&addr), sizeof(addr)) < 0) {
        ESP_LOGE(TAG, "bind failed on port %u", kDsuPort);
        close(s_sock);
        s_sock = -1;
        vTaskDelete(nullptr);
        return;
    }

    ESP_LOGI(TAG, "listening on UDP %u", kDsuPort);

    while (true) {
        esp_task_wdt_reset();

        sockaddr_in from{};
        socklen_t from_len = sizeof(from);

        for (int i = 0; i < 8; ++i) {
            from_len = sizeof(from);
            const int received = recvfrom(s_sock, s_rx_buf, sizeof(s_rx_buf), MSG_DONTWAIT,
                                          reinterpret_cast<sockaddr *>(&from), &from_len);
            if (received <= 0) {
                break;
            }
            handle_incoming(s_rx_buf, static_cast<size_t>(received), from);
        }

        if (s_client_connected) {
            sensor_service_read(s_sensors);
            send_controller_data();
        }

        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

}  // namespace

void dsu_service_start()
{
    if (xTaskCreateStatic(dsu_task, "dsu", kDsuStackWords, nullptr, 5, s_dsu_stack, &s_dsu_tcb) ==
        nullptr) {
        ESP_LOGE(TAG, "failed to create static DSU task");
    }
}
