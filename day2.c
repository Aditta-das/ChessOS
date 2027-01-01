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

static void fail(const char *msg) {
    perror(msg);
    for (;;) pause();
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

    for (int y = 0; y < size * 8; y++) {
        uint32_t *line = (uint32_t *)(screen + (top + y) * f.line_length);
        for (int x = 0; x < size * 8; x++) {
            int dark = (x / size + y / size) % 2;
            line[left + x] = dark ? 0xB58863 : 0xF0D9B5;
        }
    }
    for (;;) pause();
}