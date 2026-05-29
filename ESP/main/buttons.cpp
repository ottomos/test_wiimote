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

#include "buttons.hpp"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

namespace {

constexpr TickType_t kHoldTicks = pdMS_TO_TICKS(2000);

constexpr uint8_t kDsuShare = 0x01;
constexpr uint8_t kDsuOptions = 0x08;
constexpr uint8_t kDsuDpadUp = 0x10;
constexpr uint8_t kDsuDpadRight = 0x20;
constexpr uint8_t kDsuDpadDown = 0x40;
constexpr uint8_t kDsuDpadLeft = 0x80;
constexpr uint8_t kDsuSquare = 0x10;
constexpr uint8_t kDsuCross = 0x20;
constexpr uint8_t kDsuCircle = 0x40;
constexpr uint8_t kDsuTriangle = 0x80;

struct FakeButtonStep {
    uint8_t btn1;
    uint8_t btn2;
    uint8_t home;
};

constexpr FakeButtonStep kCycle[] = {
    {0, kDsuTriangle, 0},
    {0, kDsuCircle, 0},
    {0, kDsuSquare, 0},
    {0, kDsuCross, 0},
    {kDsuShare, 0, 0},
    {0, 0, 1},
    {kDsuDpadLeft, 0, 0},
    {kDsuDpadRight, 0, 0},
    {kDsuDpadDown, 0, 0},
    {kDsuDpadUp, 0, 0},
    {kDsuOptions, 0, 0},
};

constexpr size_t kCycleLen = sizeof(kCycle) / sizeof(kCycle[0]);

size_t s_index = 0;
TickType_t s_phase_start_ticks = 0;

void advance_if_elapsed()
{
    const TickType_t now_ticks = xTaskGetTickCount();
    if (now_ticks - s_phase_start_ticks < kHoldTicks) {
        return;
    }

    s_phase_start_ticks = now_ticks;
    s_index = (s_index + 1) % kCycleLen;
}

}  // namespace

void buttons_init()
{
    s_index = 0;
    s_phase_start_ticks = xTaskGetTickCount();
}

void buttons_read(ButtonSample &out)
{
    advance_if_elapsed();

    const FakeButtonStep &step = kCycle[s_index];
    out.btn1 = step.btn1;
    out.btn2 = step.btn2;
    out.home = step.home;
    out.touch = 0;
}
