#include <linux/fs.h>
#include <linux/init.h>
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/string.h>
#include <linux/uaccess.h>

#define MAJOR_NUM 60
#define MODULE_NAME "DEMO"
#define MAX_SIZE 50
#define CMD_REVERSE_STRING 1

static char output_string[MAX_SIZE] = "I love NCKU ES\n";

static int drv_open(struct inode *inode, struct file *file)
{
    printk(KERN_INFO MODULE_NAME ": device open\n");
    return 0;
}

static int drv_release(struct inode *inode, struct file *file)
{
    printk(KERN_INFO MODULE_NAME ": device close\n");
    return 0;
}

static ssize_t drv_read(struct file *file, char __user *buf,
                        size_t count, loff_t *ppos)
{
    size_t len = strlen(output_string);
    size_t to_copy = min_t(size_t, count, len);

    if (copy_to_user(buf, output_string, to_copy)) {
        printk(KERN_ERR MODULE_NAME ": copy_to_user failed\n");
        return -EFAULT;
    }

    printk(KERN_INFO MODULE_NAME ": read %zu bytes\n", to_copy);
    return (ssize_t)to_copy;
}

static ssize_t drv_write(struct file *file, const char __user *buf,
                         size_t count, loff_t *ppos)
{
    size_t to_copy = min_t(size_t, count, (size_t)(MAX_SIZE - 1));

    memset(output_string, 0, sizeof(output_string));

    if (copy_from_user(output_string, buf, to_copy)) {
        printk(KERN_ERR MODULE_NAME ": copy_from_user failed\n");
        return -EFAULT;
    }

    output_string[to_copy] = '\0';
    printk(KERN_INFO MODULE_NAME ": write %zu bytes\n", to_copy);
    return (ssize_t)to_copy;
}

static long drv_ioctl(struct file *file, unsigned int cmd, unsigned long arg)
{
    size_t len;
    size_t i;
    char tmp;

    switch (cmd) {
    case CMD_REVERSE_STRING:
        len = strlen(output_string);
        if (len > 0 && output_string[len - 1] == '\n')
            len--;

        for (i = 0; i < len / 2; i++) {
            tmp = output_string[i];
            output_string[i] = output_string[len - 1 - i];
            output_string[len - 1 - i] = tmp;
        }
        printk(KERN_INFO MODULE_NAME ": ioctl reversed string\n");
        return 0;

    default:
        printk(KERN_WARNING MODULE_NAME ": unknown ioctl cmd %u\n", cmd);
        return -EINVAL;
    }
}

static const struct file_operations drv_fops = {
    .owner = THIS_MODULE,
    .read = drv_read,
    .write = drv_write,
    .unlocked_ioctl = drv_ioctl,
    .open = drv_open,
    .release = drv_release,
};

static int __init demo_init(void)
{
    int ret = register_chrdev(MAJOR_NUM, "demo", &drv_fops);

    if (ret < 0) {
        printk(KERN_ERR MODULE_NAME ": register_chrdev failed (%d)\n", ret);
        return ret;
    }

    printk(KERN_INFO MODULE_NAME ": driver initialized (major=%d)\n", MAJOR_NUM);
    return 0;
}

static void __exit demo_exit(void)
{
    unregister_chrdev(MAJOR_NUM, "demo");
    printk(KERN_INFO MODULE_NAME ": driver removed\n");
}

module_init(demo_init);
module_exit(demo_exit);

MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("Character demo driver for BeagleBone Black");
