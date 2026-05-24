# Hệ thống Nhúng Giám sát Nhiệt độ & Điều khiển Quạt (Embedded Linux)

 Hệ thống thực hiện việc đọc dữ liệu nhiệt độ, độ ẩm từ cảm biến DHT22, hiển thị lên màn hình LCD qua chuẩn giao tiếp I2C, đồng thời điều khiển tốc độ quạt làm mát thông qua PWM và các nút nhấn cứng (GPIO Interrupt).

## 📁 Cấu trúc thư mục

Dự án được chia thành 2 phần chính: Kernel Space (Driver) và User Space (Application).

* **`Driver/`**: Chứa mã nguồn các Module Kernel quản lý phần cứng.
    * `dht22_driver.c`: Character device driver cho cảm biến DHT22. Tương tác trực tiếp với thanh ghi GPIO (Memory-mapped I/O) để đọc/ghi tín hiệu 1-wire và khởi tạo device node `/dev/dht22`.
    * `fan_driver.c`: Platform driver điều khiển quạt thông qua PWM (Pulse Width Modulation). Cung cấp device node `/dev/pwm_user_dev` và quản lý ngắt (Interrupt) cho 3 nút nhấn cứng: `START`, `STOP`, `SPEED_UP`.
* **`app/`**: Chứa các ứng dụng người dùng tương tác với Driver.
    * `lcd_dht22.c`: Ứng dụng đọc dữ liệu từ `/dev/dht22` và ghi chuỗi hiển thị ra màn hình LCD I2C thông qua bus `/dev/i2c-2`.
    * `app.c`: Ứng dụng dòng lệnh (CLI) để gửi lệnh điều khiển tốc độ quạt (0, 1, 2, 3) xuống thiết bị `/dev/pwm_user_dev`.

## 🛠️ Yêu cầu Phần cứng & Kết nối

* **Board phát triển**: Hỗ trợ các kit chạy Linux nhúng (cấu hình thanh ghi trong code đang map với dòng SoC AM335x - vd: BeagleBone Black).
* **Cảm biến DHT22**: Kết nối với chân GPIO thuộc dải `GPIO1` (Pin 13).
* **Màn hình LCD I2C**: Kết nối vào bus I2C số 2 (`/dev/i2c-2`), địa chỉ I2C mặc định là `0x27`.
* **Quạt làm mát & Mạch công suất**: Kết nối với chân băm xung PWM (`fan-pwm` trong Device Tree).
* **Nút nhấn**: 3 nút nhấn (kích hoạt mức thấp - Falling Edge) tương ứng với các khai báo `start`, `stop`, `up` trong Device Tree.

## 🚀 Hướng dẫn Biên dịch và Sử dụng

### 1. Biên dịch và nạp Driver (Kernel Space)
Di chuyển vào thư mục `Driver` và sử dụng Makefile (đảm bảo bạn đã trỏ đúng biến `KERNELDIR` tới source kernel đang dùng):

```bash
cd Driver
make
Sau khi biên dịch thành công file .ko, tiến hành nạp driver vào kernel:
sudo insmod dht22_driver.ko
sudo insmod fan_driver.ko
2. Biên dịch Ứng dụng (User Space)
Di chuyển vào thư mục app và sử dụng trình biên dịch GCC:
cd ../app
gcc lcd_dht22.c -o lcd_dht22
gcc app.c -o fan_app
3. Chạy Ứng dụng
A. Ứng dụng hiển thị Nhiệt độ/Độ ẩm:
Chạy nền ứng dụng để liên tục cập nhật dữ liệu từ DHT22 lên LCD:
sudo ./lcd_dht22 &
B. Ứng dụng điều khiển Quạt bằng lệnh:
Bạn có thể điều khiển quạt thông qua nút nhấn cứng, hoặc dùng lệnh trên terminal:
sudo ./fan_app 0   # Tắt quạt (OFF)
sudo ./fan_app 1   # Bật quạt mức 1 (Duty cycle 500000)
sudo ./fan_app 2   # Bật quạt mức 2 (Duty cycle 750000)
sudo ./fan_app 3   # Bật quạt mức 3 (Duty cycle 1000000)
