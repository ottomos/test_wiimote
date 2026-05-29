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

#include "blink.hpp"

#include "driver/gpio.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/timers.h"

namespace {

constexpr gpio_num_t kLedGpio = GPIO_NUM_8;
constexpr TickType_t kPeriodTicks = pdMS_TO_TICKS(500);

static const char *TAG = "blink";
static TimerHandle_t s_timer = nullptr;
static StaticTimer_t s_timer_buf{};

void blink_timer_cb(TimerHandle_t /*handle*/)
{
    static int level = 0;
    level ^= 1;
    gpio_set_level(kLedGpio, level);
}

}  // namespace

void blink_start()
{
    gpio_config_t io{};
    io.pin_bit_mask = 1ULL << kLedGpio;
    io.mode = GPIO_MODE_OUTPUT;
    io.pull_up_en = GPIO_PULLUP_DISABLE;
    io.pull_down_en = GPIO_PULLDOWN_DISABLE;
    io.intr_type = GPIO_INTR_DISABLE;
    ESP_ERROR_CHECK(gpio_config(&io));

    gpio_set_level(kLedGpio, 1);

    s_timer = xTimerCreateStatic("blink", kPeriodTicks, pdTRUE, nullptr, blink_timer_cb,
                                 &s_timer_buf);
    ESP_ERROR_CHECK(s_timer == nullptr ? ESP_FAIL : ESP_OK);
    ESP_ERROR_CHECK(xTimerStart(s_timer, 0) == pdPASS ? ESP_OK : ESP_FAIL);

    ESP_LOGI(TAG, "LED blink started on GPIO%d (%lu ms)", kLedGpio,
             static_cast<unsigned long>(kPeriodTicks * portTICK_PERIOD_MS));
}
