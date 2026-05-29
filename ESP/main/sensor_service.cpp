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

#include "sensor_service.hpp"

#include "buttons.hpp"
#include "ir.hpp"
#include "motion.hpp"

namespace {

uint32_t s_step = 0;

}  // namespace

void sensor_service_init()
{
    motion_init();
    ir_init();
    buttons_init();
}

void sensor_service_read(SensorSnapshot &out)
{
    MotionSample motion{};
    motion_read(s_step, motion);
    out.accel_x = motion.accel_x;
    out.accel_y = motion.accel_y;
    out.accel_z = motion.accel_z;
    out.gyro_x = motion.gyro_x;
    out.gyro_y = motion.gyro_y;
    out.gyro_z = motion.gyro_z;

    ir_read(s_step, out.ir_data);

    ButtonSample buttons{};
    buttons_read(buttons);
    out.btn1 = buttons.btn1;
    out.btn2 = buttons.btn2;
    out.home = buttons.home;
    out.touch = buttons.touch;

    ++s_step;
}
