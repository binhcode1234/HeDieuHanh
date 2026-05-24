include <fcntl.h>
#include <unistd.h>
#include <stdio.h>
#include <string.h>

int main(int argc, char *argv[]) {
    // Kiểm tra số lượng đối số truyền vào
    if (argc != 2) {
        printf("Usage: %s [0=OFF | 1 | 2 | 3]\n", argv[0]);
        return 1;
    }

    char *target;
    // Phân tích giá trị đầu vào
    if (strcmp(argv[1], "0") == 0) {
        target = "OFF";
    } else if (strcmp(argv[1], "1") == 0 ||
               strcmp(argv[1], "2") == 0 ||
               strcmp(argv[1], "3") == 0) {
        target = argv[1];
    } else {
        printf("Usage: %s [0=OFF | 1 | 2 | 3]\n", argv[0]);
        return 1;
    }

    // Mở thiết bị
    int fd = open("/dev/pwm_user_dev", O_WRONLY);
    if (fd < 0) {
        perror("open /dev/pwm_user_dev");
        return 1;
    }

    // Ghi lệnh xuống thiết bị
    if (write(fd, target, strlen(target)) < 0) {
        perror("write failed");
        close(fd);
        return 1;
    }

    close(fd);
    return 0;
}
