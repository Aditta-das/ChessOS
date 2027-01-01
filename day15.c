#include <fcntl.h>
#include <linux/fb.h>
#include <linux/kd.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <termios.h>
#include <unistd.h>
#include "chess.h"
#include "pieces.h"

static void fail(const char *msg) {
    perror(msg);
    for (;;) pause();
}

int main(void) {
    mkdir("/dev", 0755);
    mount("devtmpfs", "/dev", "devtmpfs", 0, NULL);
    sleep(2);
    load_pieces();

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
    if (tty < 0) fail("tty");
    ioctl(tty, KDSETMODE, KD_GRAPHICS);

    struct termios t;
    tcgetattr(tty, &t);
    cfmakeraw(&t);
    tcsetattr(tty, TCSANOW, &t);

    int size = (v.xres < v.yres ? v.xres : v.yres) / 8;
    int left = (v.xres - size * 8) / 2;
    int top  = (v.yres - size * 8) / 2;
    int col = 4, row = 6, selected = -1;
    int pending = -1, choice = 0;       // promotion square and menu choice
    memset(screen, 0x50, f.smem_len);

    for (;;) {
        int checked = check_square();
        int state = game_state();

        for (int y = 0; y < size * 8 && left >= 40; y++) {
            uint32_t *line = (uint32_t *)(screen + (top + y) * f.line_length);
            uint32_t c = 0x505050;
            if (state == 0 && white_turn && y >= size * 7) c = 0xFFFFFF;
            if (state == 0 && !white_turn && y < size) c = 0x000000;
            if (state == 1 && (white_turn ? y < size * 4 : y >= size * 4))
                c = 0x30B050;
            if (state == 2) c = 0xE0A030;
            for (int x = left - 30; x < left - 10; x++) line[x] = c;
        }

        for (int y = 0; y < size * 8; y++) {
            uint32_t *line = (uint32_t *)(screen + (top + y) * f.line_length);
            for (int x = 0; x < size * 8; x++) {
                int dark = (x / size + y / size) % 2;
                uint32_t color = dark ? 0xB58863 : 0xF0D9B5;
                int sq = y / size * 8 + x / size;
                char piece = board[sq];
                int edge = x % size < 5 || x % size >= size - 5 ||
                           y % size < 5 || y % size >= size - 5;
                if (sq == selected) color = 0xF6F669;
                if (sq == checked) color = 0xE04040;
                if (sq == row * 8 + col && edge) color = 0x2060FF;

                int i = x / size - 2;           // promotion menu
                if (pending >= 0 && y / size == 3 && i >= 0 && i < 4) {
                    piece = white_turn ? "QRBN"[i] : "qrbn"[i];
                    color = (i == choice && edge) ? 0x2060FF : 0x909090;
                }
                line[left + x] =
                    piece_pixel(piece, x % size, y % size, size, color);
            }
        }

        char k[3] = {0};
        if (read(tty, k, sizeof k) <= 0) continue;

        if (pending >= 0) {                     // choosing a piece
            if (k[0] == 27 && k[2] == 'C' && choice < 3) choice++;
            if (k[0] == 27 && k[2] == 'D' && choice > 0) choice--;
            if (k[0] == 27 && k[1] == 0) pending = -1;     // Esc: cancel
            if (k[0] == '\r') {
                move_piece(selected, pending, "qrbn"[choice]);
                selected = pending = -1;
            }
            continue;
        }

        if (k[0] == 27 && k[1] == '[') {
            if (k[2] == 'A' && row > 0) row--;
            if (k[2] == 'B' && row < 7) row++;
            if (k[2] == 'C' && col < 7) col++;
            if (k[2] == 'D' && col > 0) col--;
        }
        if (k[0] == '\r') {
            int sq = row * 8 + col;
            if (own_piece(sq)) selected = sq;
            else if (selected >= 0) {
                if (needs_promotion(selected, sq)) {
                    pending = sq;
                    choice = 0;
                }
                else if (move_piece(selected, sq, 'q')) selected = -1;
            }
        }
        if (k[0] == 'n') {
            new_game();
            selected = -1;
            col = 4;
            row = 6;
        }
    }
}