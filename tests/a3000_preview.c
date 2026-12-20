// SPDX-License-Identifier: GPL-3.0-only
// Exercise the pilot's real heading detector with synthetic guest memory.
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../presto/app/trio/pilot.c"

static unsigned page, left, marker, mask;
static bool read_screen(uint32_t addr, uint8_t *out) {
    static const unsigned offset[] = {0, 4, 644, 968, 40, 1008};
    static const unsigned bits[] = {0xffffffffu, 0xff, 0xffff00, 0xffffffffu, 0xffffff00, 0xff00ffff};
    unsigned byte = addr & 3u;
    addr &= ~3u;
    if (addr == 0x654b8) {
        *out = marker >> (8 * byte);
        return true;
    }
    if (addr < page || addr >= page + 80 * 1024) return false;
    *out = 0;
    for (unsigned i = 0; i < 6; ++i)
        if (addr == page + 7 * 320 + left + offset[i] && (mask & (1u << i)))
            *out = bits[i] >> (8 * byte);
    return true;
}

int main(void) {
    static Arc io;
    io.read_byte = read_screen;
    hw = &io;
    for (unsigned bank = 0; bank < 2; ++bank) {
        page = bank ? 0x1fd8000 : 0x1fec000;
        for (left = 80; left <= 128; left += 4) {
            mask = 63;
            marker = 21; // Still on the chart, stale pixels in a screen bank.
            assert(!data_heading());
            marker = 0x69d98;
            assert(data_heading());
            for (unsigned missing = 0; missing < 6; ++missing) {
                mask = 63 ^ (1u << missing);
                assert(!data_heading());
            }
        }
    }
    assert(!invalid);
    puts("Both screen banks, 13 alignments, stale charts and incomplete headings passed");
}
