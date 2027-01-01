#include <fcntl.h>
#include <linux/fb.h>
#include <linux/kd.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <unistd.h>
#include <termios.h>
#include <ctype.h>
#include <string.h>
#include "chess.h"

static void fail(const char *msg) {
    perror(msg);
    for (;;) pause();
}

// 5x7 letters: P N B R Q K
static const char *font[6] = {
    "####.#...##...#####.#....#....#....",
    "#...###..##.#.##..###...##...##...#",
    "####.#...##...#####.#...##...#####.",
    "####.#...##...#####.#.#..#..#.#...#",
    ".###.#...##...##...##.#.##..#..##.#",
    "#...##..#.#.#..##...#.#..#..#.#...#",
};

static int inside(char piece, int px, int py, int scale) {
    if (piece == '.' || px < 0 || py < 0) return 0;
    int gx = px / scale, gy = py / scale;
    if (gx >= 5 || gy >= 7) return 0;
    int n = strchr("PNBRQK", toupper(piece)) - "PNBRQK";
    return font[n][gy * 5 + gx] == '#';
}

int main(void) {
    mkdir("/dev", 0755);
    mount("devtmpfs", "/dev", "devtmpfs", 0, NULL);
    sleep(2);

    int fd = open("/dev/fb0", O_RDWR);
    if (fd < 0) fail("open /dev/fb0");
    struct fb_var_screeninfo v;
    struct fb_fix_screeninfo f;
    if (ioctl(fd, FBIOGET_VSCREENINFO, &v) < 0) fail("vinfo");
    if (ioctl(fd, FBIOGET_FSCREENINFO, &f) < 0) fail("finfo");
    if (v.bits_per_pixel != 32) fail("need 32-bit color");
    uint8_t *screen = mmap(NULL, f.smem_len, PROT_READ | PROT_WRITE,
                           MAP_SHARED, fd, 0);
    if (screen == MAP_FAILED) fail("mmap");

    int tty = open("/dev/tty0", O_RDWR);
    ioctl(tty, KDSETMODE, KD_GRAPHICS);

    int size = (v.xres < v.yres ? v.xres : v.yres) / 8;
    int left = (v.xres - size * 8) / 2;
    int top  = (v.yres - size * 8) / 2;

        struct termios t;               // get each key at once
    tcgetattr(tty, &t);
    cfmakeraw(&t);
    tcsetattr(tty, TCSANOW, &t);

    int col = 4, row = 6, selected = -1;    // cursor on e2

    for (;;) {
        for (int y = 0; y < size * 8; y++) {
            uint32_t *line = (uint32_t *)(screen + (top + y) * f.line_length);
            for (int x = 0; x < size * 8; x++) {
                int dark = (x / size + y / size) % 2;
                uint32_t color = dark ? 0xB58863 : 0xF0D9B5;
                int sq = y / size * 8 + x / size;
                int edge = x % size < 5 || x % size >= size - 5 ||
                           y % size < 5 || y % size >= size - 5;
                if (sq == selected) color = 0xF6F669;
                if (sq == row * 8 + col && edge) color = 0x2060FF;
                                char p = board[sq];
                int s = size / 12;
                int px = x % size - (size - 5 * s) / 2;
                int py = y % size - (size - 7 * s) / 2;
                if (inside(p, px - 3, py - 3, s)) color = 0x777777;  // shadow
                if (inside(p, px, py, s))
                    color = isupper(p) ? 0xFFFFFF : 0x000000;
                line[left + x] = color;
            }
        }

        char k[3] = {0};
        if (read(tty, k, sizeof k) <= 0) continue;
        if (k[0] == 27 && k[1] == '[') {        // arrow keys
            if (k[2] == 'A' && row > 0) row--;
            if (k[2] == 'B' && row < 7) row++;
            if (k[2] == 'C' && col < 7) col++;
            if (k[2] == 'D' && col > 0) col--;
        }
        if (k[0] == '\r') selected = row * 8 + col;  // Enter
    }
}