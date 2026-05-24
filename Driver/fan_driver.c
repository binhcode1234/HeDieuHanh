#include <linux/module.h>
#include <linux/init.h>
#include <linux/mod_devicetable.h>
#include <linux/property.h>
#include <linux/platform_device.h>
#include <linux/of_device.h>
#include <linux/gpio/consumer.h>
#include <linux/of.h>
#include <linux/proc_fs.h>
#include <linux/miscdevice.h>
#include <linux/uaccess.h>
#include <linux/pwm.h>
#include <linux/kernel.h>
#include <linux/slab.h>
#include <linux/string.h>
#include <linux/interrupt.h>

struct pwm_device *pwm;
static struct gpio_desc *gpio_start = NULL;
static struct gpio_desc *gpio_stop = NULL;
static struct gpio_desc *gpio_up = NULL;

int irq_start = 0;
int irq_stop = 0;
int irq_up = 0;

// ÐÃ FIX: Tang m?nh chu k? nhi?m v? (Duty Cycle) d? qu?t có d? công su?t quay
int mode[4] = {0, 500000, 750000, 1000000}; 
char mode_ch[4] = {'0','1','2','3'};
char current_mode = '0';
int current_level = 0;

static ssize_t pwm_user_write(struct file *file, const char __user *buf, size_t len, loff_t *pos) {
    char kbuf[4] = {0};
    if (len > 3) len = 3;
    if (copy_from_user(kbuf, buf, len)) return -EFAULT;
    
    if (strncmp(kbuf, "OFF", 3) == 0 || kbuf[0] == '0') {
        current_level = 0;
    } else if (kbuf[0] == '1') {
        current_level = 1;
    } else if (kbuf[0] == '2') {
        current_level = 2;
    } else if (kbuf[0] == '3') {
        current_level = 3;
    } else {
        return -EINVAL;
    }
    pwm_config(pwm, mode[current_level], pwm->args.period);
    current_mode = mode_ch[current_level];
    return len;
}

static ssize_t pwm_user_read(struct file *file, char __user *buf, size_t len, loff_t *pos) {
    if (*pos > 0) return 0;
    if (copy_to_user(buf, &current_mode, 1)) return -EFAULT;
    *pos += 1;
    return 1;
}

static int pwm_user_open(struct inode *inode, struct file *file) {
    pr_info("pwm_user_dev opened\n");
    return 0;
}

static int pwm_user_close(struct inode *inodep, struct file *filp) {
    pr_info("pwm_user_dev closed\n");
    return 0;
}

static const struct file_operations pwm_user_fops = {
    .owner = THIS_MODULE,
    .write = pwm_user_write,
    .read = pwm_user_read,
    .open = pwm_user_open,
    .release = pwm_user_close
};

struct miscdevice pwm_user_device = {
    .minor = MISC_DYNAMIC_MINOR,
    .name = "pwm_user_dev",
    .fops = &pwm_user_fops,
};

static irqreturn_t gpio_start_handler(int irq, void *dev_id) {
    printk("BTN_START is pressed\n");
    current_level = 1;
    pwm_config(pwm, mode[current_level], pwm->args.period);
    current_mode = mode_ch[current_level];
    return IRQ_HANDLED;
}

static irqreturn_t gpio_stop_handler(int irq, void *dev_id) {
    printk("BTN_STOP is pressed\n");
    current_level = 0;
    pwm_config(pwm, mode[current_level], pwm->args.period);
    current_mode = mode_ch[current_level];
    return IRQ_HANDLED;
}

static irqreturn_t gpio_speedup_handler(int irq, void *dev_id) {
    printk("BTN_SPEED_UP is pressed\n");
    if (current_level == 0) {
        printk("Fan is OFF. Press START first.\n");
        return IRQ_HANDLED;
    }
    if (current_level < 3) {
        current_level++;
        pwm_config(pwm, mode[current_level], pwm->args.period);
        current_mode = mode_ch[current_level];
        printk("Fan speed increased to level %d\n", current_level);
    } else {
        printk("Already at max speed.\n");
    }
    return IRQ_HANDLED;
}

static int my_pdrv_probe(struct platform_device *pdev) {
    int ret;
    struct device *dev = &pdev->dev;
    
    pwm = pwm_get(dev, "fan-pwm");
    if (IS_ERR(pwm)) {
        pr_err("PWM get failed\n");
        return -1;
    }
    
    // BTN_START
    gpio_start = gpiod_get(dev, "start", GPIOD_IN);
    irq_start = gpiod_to_irq(gpio_start);
    request_irq(irq_start, gpio_start_handler, IRQF_TRIGGER_FALLING, "btn_start", NULL);
    
    // BTN_STOP
    gpio_stop = gpiod_get(dev, "stop", GPIOD_IN);
    irq_stop = gpiod_to_irq(gpio_stop);
    request_irq(irq_stop, gpio_stop_handler, IRQF_TRIGGER_FALLING, "btn_stop", NULL);
    
    // BTN_SPEED_UP
    gpio_up = gpiod_get(dev, "up", GPIOD_IN);
    irq_up = gpiod_to_irq(gpio_up);
    request_irq(irq_up, gpio_speedup_handler, IRQF_TRIGGER_FALLING, "btn_up", NULL);
    
    misc_register(&pwm_user_device);
    pwm_config(pwm, 0, pwm->args.period);
    pwm_enable(pwm);
    
    return 0;
}

static void my_pdrv_remove(struct platform_device *pdev) {
    pwm_disable(pwm);
    pwm_put(pwm);
    gpiod_put(gpio_start);
    gpiod_put(gpio_stop);
    gpiod_put(gpio_up);
    free_irq(irq_start, NULL);
    free_irq(irq_stop, NULL);
    free_irq(irq_up, NULL);
    misc_deregister(&pwm_user_device);
}

static const struct of_device_id pwm_dt_ids[] = {
    { .compatible = "fans_device", },
    { }
};
MODULE_DEVICE_TABLE(of, pwm_dt_ids);

static struct platform_driver mypdrv = {
    .probe = my_pdrv_probe,
    .remove = my_pdrv_remove,
    .driver = {
        .name = "pwm-fan",
        .of_match_table = pwm_dt_ids,
    },
};

// ÐÃ FIX: Thêm hàm hi?n th? log thông báo n?p thành công rõ ràng khi insmod
static int __init fan_init(void) {
    int ret = platform_driver_register(&mypdrv);
    if (ret == 0) {
        pr_info("[FAN] Driver khoi tao THANH CONG!\n");
    } else {
        pr_err("[FAN] Loi khi nap driver!\n");
    }
    return ret;
}

static void __exit fan_exit(void) {
    platform_driver_unregister(&mypdrv);
    pr_info("[FAN] Da go bo driver!\n");
}

module_init(fan_init);
module_exit(fan_exit);
MODULE_LICENSE("GPL");
