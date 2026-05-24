#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/fs.h>
#include <linux/uaccess.h>
#include <linux/io.h>
#include <linux/delay.h>
#include <linux/device.h>
#include <linux/version.h>

#define GPIO1_BASE_ADDR     0x4804C000
#define GPIO_SIZE           0x1000
#define DHT22_PIN           13
#define DHT22_MASK          (1 << DHT22_PIN)

#define GPIO_OE             0x134
#define GPIO_DATAIN         0x138
#define GPIO_SETDATAOUT     0x194
#define GPIO_CLEARDATAOUT   0x190

static void __iomem *gpio_base;
static int major;
static struct class *cls;

static inline void gpio_set_output(void) {
    u32 val = ioread32(gpio_base + GPIO_OE);
    val &= ~DHT22_MASK;
    iowrite32(val, gpio_base + GPIO_OE);
}

static inline void gpio_set_input(void) {
    u32 val = ioread32(gpio_base + GPIO_OE);
    val |= DHT22_MASK;
    iowrite32(val, gpio_base + GPIO_OE);
}

static inline void gpio_write_low(void) {
    iowrite32(DHT22_MASK, gpio_base + GPIO_CLEARDATAOUT);
}

static inline void gpio_write_high(void) {
    iowrite32(DHT22_MASK, gpio_base + GPIO_SETDATAOUT);
}

static inline int gpio_read(void) {
    return (ioread32(gpio_base + GPIO_DATAIN) & DHT22_MASK) != 0;
}

static int wait_for_state(int expected, int timeout_us) {
    while (((gpio_read() ? 1 : 0) != expected) && timeout_us--) {
        udelay(1);
    }
    return (timeout_us > 0) ? 0 : -ETIMEDOUT;
}

static int read_dht22_data(u16 *humidity, s16 *temperature) {
    u8 bits[5] = {0};
    int i, j, ret;

    gpio_set_output();
    gpio_write_low();
    mdelay(2);
    gpio_write_high();
    udelay(40);
    gpio_set_input();

    if ((ret = wait_for_state(0, 100)) < 0) return ret;
    if ((ret = wait_for_state(1, 100)) < 0) return ret;
    if ((ret = wait_for_state(0, 100)) < 0) return ret;

    for (j = 0; j < 5; j++) {
        for (i = 0; i < 8; i++) {
            if ((ret = wait_for_state(1, 100)) < 0) return ret;
            udelay(30);
            if (gpio_read()) {
                bits[j] |= (1 << (7 - i));
                if ((ret = wait_for_state(0, 100)) < 0) return ret;
            }
        }
    }

    if ((u8)(bits[0] + bits[1] + bits[2] + bits[3]) != bits[4])
        return -EIO;

    *humidity = (bits[0] << 8) | bits[1];
    *temperature = ((bits[2] & 0x7F) << 8) | bits[3];
    if (bits[2] & 0x80) *temperature = -(*temperature);

    return 0;
}

static ssize_t dht22_read(struct file *f, char __user *buf, size_t len, loff_t *off) {
    u16 h = 0;
    s16 t = 0;
    char out[64];
    int ret, n;
    s16 t_abs;

    if (*off > 0) return 0;

    ret = read_dht22_data(&h, &t);
    if (ret != 0) {
        n = scnprintf(out, sizeof(out), "DHT22 read error: %d\n", ret);
        if (copy_to_user(buf, out, n)) return -EFAULT;
        *off += n;
        return n;
    }

    t_abs = (t < 0) ? -t : t;
    n = scnprintf(out, sizeof(out), "Temp: %s%d.%d C, Humid: %d.%d %%\n",
                  (t < 0) ? "-" : "", t_abs / 10, t_abs % 10, h / 10, h % 10);
                  
    if (copy_to_user(buf, out, n)) return -EFAULT;
    *off += n;
    return n;
}

static struct file_operations fops = {
    .owner = THIS_MODULE,
    .read = dht22_read,
};

static int __init dht22_init(void) {
    major = register_chrdev(0, "dht22", &fops);
    if (major < 0) {
        pr_err("[DHT22] Dang ky that bai!\n");
        return major;
    }

#if LINUX_VERSION_CODE >= KERNEL_VERSION(6, 4, 0)
    cls = class_create("dht22_class");
#else
    cls = class_create(THIS_MODULE, "dht22_class");
#endif

    if (IS_ERR(cls)) {
        unregister_chrdev(major, "dht22");
        return PTR_ERR(cls);
    }
    
    device_create(cls, NULL, MKDEV(major, 0), NULL, "dht22");

    gpio_base = ioremap(GPIO1_BASE_ADDR, GPIO_SIZE);
    if (!gpio_base) {
        device_destroy(cls, MKDEV(major, 0));
        class_destroy(cls);
        unregister_chrdev(major, "dht22");
        return -ENOMEM;
    }
    
    pr_info("[DHT22] Khoi tao driver THANH CONG!\n");
    return 0;
}

static void __exit dht22_exit(void) {
    device_destroy(cls, MKDEV(major, 0));
    class_destroy(cls);
    unregister_chrdev(major, "dht22");
    iounmap(gpio_base);
    pr_info("[DHT22] Da go bo driver!\n");
}

module_init(dht22_init);
module_exit(dht22_exit);
MODULE_LICENSE("GPL");
