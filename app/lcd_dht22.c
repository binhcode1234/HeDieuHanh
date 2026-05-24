#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <linux/i2c-dev.h>
#include <sys/ioctl.h>

#define I2C_BUS "/dev/i2c-2"
#define LCD_ADDR 0x27
#define ENABLE 0b00000100
#define BACKLIGHT 0b00001000

int lcd_fd;

void lcd_toggle_enable(char data) {
    usleep(500);
    write(lcd_fd, &data, 1);
    data |= ENABLE;
    write(lcd_fd, &data, 1);
    usleep(500);
    data &= ~ENABLE;
    write(lcd_fd, &data, 1);
    usleep(500);
}

void lcd_send_byte(char bits, int mode) {
    char high = mode | (bits & 0xF0) | BACKLIGHT;
    char low = mode | ((bits << 4) & 0xF0) | BACKLIGHT;
    write(lcd_fd, &high, 1);
    lcd_toggle_enable(high);
    write(lcd_fd, &low, 1);
    lcd_toggle_enable(low);
}

void lcd_init() {
    lcd_send_byte(0x33, 0);
    lcd_send_byte(0x32, 0);
    lcd_send_byte(0x28, 0);
    lcd_send_byte(0x0C, 0);
    lcd_send_byte(0x06, 0);
    lcd_send_byte(0x01, 0);
    usleep(2000);
}

void lcd_set_cursor(int line) {
    lcd_send_byte((line == 0) ? 0x80 : 0xC0, 0);
}

void lcd_print(const char *str) {
    while (*str) lcd_send_byte(*str++, 1);
}

int main() {
    lcd_fd = open(I2C_BUS, O_RDWR);
    if (lcd_fd >= 0) {
        ioctl(lcd_fd, I2C_SLAVE, LCD_ADDR);
        lcd_init();
    }

    while (1) {
        FILE *fp = fopen("/dev/dht22", "r");
        if (!fp) {
            lcd_send_byte(0x01, 0);
            usleep(2000);
            lcd_set_cursor(0);
            lcd_print("Read FAIL");
            sleep(2);
            continue;
        }
        char raw[64];
        fgets(raw, sizeof(raw), fp);
        fclose(fp);

        int t_int = 0, t_dec = 0, h_int = 0, h_dec = 0;
        int ret = sscanf(raw, "Temp: %d.%d C, Humid: %d.%d %%", &t_int, &t_dec, &h_int, &h_dec);

        if (ret == 4) {
            char display_str[17];
            lcd_send_byte(0x01, 0);
            usleep(2000);
            lcd_set_cursor(0);
            lcd_print("DHT22 Sensor");
            lcd_set_cursor(1);
            snprintf(display_str, sizeof(display_str), "T:%d.%dC H:%d.%d%%", t_int, t_dec, h_int, h_dec);
            lcd_print(display_str);
        } else {
            lcd_send_byte(0x01, 0);
            usleep(2000);
            lcd_set_cursor(0);
            lcd_print("READ ERR");
        }
        sleep(2);
    }
    close(lcd_fd);
    return 0;
}
