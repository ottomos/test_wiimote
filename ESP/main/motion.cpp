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

#include "motion.hpp"

namespace {

void get_accel_rectangle(uint32_t step, float &x, float &y)
{
    constexpr float kMinG = -0.7f;
    constexpr float kMaxG = 0.7f;
    const uint32_t phase = step % 400;

    if (phase < 100) {
        x = kMinG + (static_cast<float>(phase) / 100.0f) * (kMaxG - kMinG);
        y = kMaxG;
    } else if (phase < 200) {
        x = kMaxG;
        y = kMaxG - ((static_cast<float>(phase - 100) / 100.0f) * (kMaxG - kMinG));
    } else if (phase < 300) {
        x = kMaxG - ((static_cast<float>(phase - 200) / 100.0f) * (kMaxG - kMinG));
        y = kMinG;
    } else {
        x = kMinG;
        y = kMinG + ((static_cast<float>(phase - 300) / 100.0f) * (kMaxG - kMinG));
    }
}

void get_gyro_rectangle(uint32_t step, float &x, float &y, float &z)
{
    constexpr float kRateDegPerSec = 90.0f;
    const uint32_t phase = step % 400;

    x = 0.0f;
    y = 0.0f;
    z = 0.0f;

    if (phase < 100) {
        y = kRateDegPerSec;
    } else if (phase < 200) {
        x = -kRateDegPerSec;
    } else if (phase < 300) {
        y = -kRateDegPerSec;
    } else {
        x = kRateDegPerSec;
    }
}

}  // namespace

void motion_init() {}

void motion_read(uint32_t step, MotionSample &out)
{
    get_accel_rectangle(step, out.accel_x, out.accel_y);
    out.accel_z = 1.0f;
    get_gyro_rectangle(step, out.gyro_x, out.gyro_y, out.gyro_z);
}
