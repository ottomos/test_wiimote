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

#include "ir.hpp"

namespace {

void pack_ir_dot(int x, int y, int size, uint8_t out[3])
{
    x = x < 0 ? 0 : (x > 1023 ? 1023 : x);
    y = y < 0 ? 0 : (y > 1023 ? 1023 : y);
    size = size < 0 ? 0 : (size > 15 ? 15 : size);

    out[0] = static_cast<uint8_t>(x & 0xFF);
    out[1] = static_cast<uint8_t>(y & 0xFF);
    out[2] = static_cast<uint8_t>(((x >> 8) & 0x03) | (((y >> 8) & 0x03) << 2) | ((size & 0x0F) << 4));
}

}  // namespace

void ir_init() {}

void ir_read(uint32_t step, etl::array<uint8_t, 12> &out)
{
    constexpr int cx = 512;
    constexpr int cy = 384;
    constexpr int radius = 200;
    const int angle = static_cast<int>(step % 360);
    const int ir_x = cx + (angle * radius) / 360;
    const int ir_y = cy + ((angle * 2) % radius);

    pack_ir_dot(ir_x, ir_y, 8, &out[0]);
    pack_ir_dot(0, 0, 0, &out[3]);
    pack_ir_dot(0, 0, 0, &out[6]);
    pack_ir_dot(0, 0, 0, &out[9]);
}
