/*
 * UART Character Device Driver
 * 
 * This module implements a character device driver for UART communication.
 * It provides file operations (open, close, read, write, ioctl) for UART access.
 * 
 * Author: Device Driver Development
 * Date: March 2024
 */

#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/init.h>
#include <linux/cdev.h>
#include <linux/fs.h>
#include <linux/device.h>
#include <linux/uaccess.h>
#include <linux/kfifo.h>
#include <linux/spinlock.h>
#include <linux/wait.h>
#include <linux/sched.h>
#include <linux/ioctl.h>

/* Module Information */
MODULE_LICENSE("GPL");
MODULE_AUTHOR("Device Driver Development");
MODULE_DESCRIPTION("Linux UART Character Device Driver");
MODULE_VERSION("1.0");

/* Device Configuration */
#define DEVICE_NAME "uart_dev"
#define CLASS_NAME "uart_class"
#define UART_BUFFER_SIZE 4096
#define UART_DEVICE_COUNT 1

/* IOCTL Command Definitions */
#define UART_IOC_MAGIC 'U'
#define UART_GET_BAUD_RATE _IOR(UART_IOC_MAGIC, 1, unsigned int)
#define UART_SET_BAUD_RATE _IOW(UART_IOC_MAGIC, 2, unsigned int)
#define UART_GET_DATA_BITS _IOR(UART_IOC_MAGIC, 3, unsigned int)
#define UART_SET_DATA_BITS _IOW(UART_IOC_MAGIC, 4, unsigned int)

/* UART Device Structure */
typedef struct {
    struct cdev cdev;
    struct device *device;
    unsigned int baud_rate;
    unsigned int data_bits;
    unsigned int stop_bits;
    char parity;
    unsigned char tx_buffer[UART_BUFFER_SIZE];
    unsigned char rx_buffer[UART_BUFFER_SIZE];
    spinlock_t tx_lock;
    spinlock_t rx_lock;
    wait_queue_head_t read_queue;
    wait_queue_head_t write_queue;
    size_t rx_count;
    size_t tx_count;
    int is_open;
} uart_device_t;

/* Global variables */
static uart_device_t uart_dev;
static dev_t device_number;
static struct class *uart_class = NULL;

/* Function Prototypes */
static int uart_open(struct inode *inode, struct file *file);
static int uart_release(struct inode *inode, struct file *file);
static ssize_t uart_read(struct file *file, char __user *buf, size_t count, loff_t *ppos);
static ssize_t uart_write(struct file *file, const char __user *buf, size_t count, loff_t *ppos);
static long uart_ioctl(struct file *file, unsigned int cmd, unsigned long arg);

/* File Operations Structure */
static struct file_operations uart_fops = {
    .owner = THIS_MODULE,
    .open = uart_open,
    .release = uart_release,
    .read = uart_read,
    .write = uart_write,
    .unlocked_ioctl = uart_ioctl,
};

/*
 * uart_open - Open the UART device
 * @inode: inode structure
 * @file: file structure
 * Return: 0 on success, negative error code on failure
 */
static int uart_open(struct inode *inode, struct file *file)
{
    unsigned long flags;

    pr_info("UART Device: Open called\n");

    spin_lock_irqsave(&uart_dev.tx_lock, flags);
    
    if (uart_dev.is_open) {
        spin_unlock_irqrestore(&uart_dev.tx_lock, flags);
        pr_warn("UART Device: Already open\n");
        return -EBUSY;
    }

    uart_dev.is_open = 1;
    uart_dev.rx_count = 0;
    uart_dev.tx_count = 0;
    
    spin_unlock_irqrestore(&uart_dev.tx_lock, flags);

    /* Store device pointer in private data */
    file->private_data = &uart_dev;

    return 0;
}

/*
 * uart_release - Close the UART device
 * @inode: inode structure
 * @file: file structure
 * Return: 0 on success
 */
static int uart_release(struct inode *inode, struct file *file)
{
    unsigned long flags;

    pr_info("UART Device: Release called\n");

    spin_lock_irqsave(&uart_dev.tx_lock, flags);
    uart_dev.is_open = 0;
    spin_unlock_irqrestore(&uart_dev.tx_lock, flags);

    /* Wake up any waiting processes */
    wake_up_interruptible(&uart_dev.read_queue);
    wake_up_interruptible(&uart_dev.write_queue);

    return 0;
}

/*
 * uart_read - Read data from UART device
 * @file: file structure
 * @buf: user space buffer
 * @count: number of bytes to read
 * @ppos: file position pointer
 * Return: number of bytes read, 0 on EOF, or negative error code
 */
static ssize_t uart_read(struct file *file, char __user *buf, size_t count, loff_t *ppos)
{
    uart_device_t *dev = (uart_device_t *)file->private_data;
    unsigned long flags;
    ssize_t bytes_read = 0;
    size_t available;

    pr_debug("UART Device: Read called, count=%zu\n", count);

    if (count == 0)
        return 0;

    spin_lock_irqsave(&dev->rx_lock, flags);

    /* Check if there's data in RX buffer */
    available = dev->rx_count;
    if (available == 0) {
        spin_unlock_irqrestore(&dev->rx_lock, flags);
        
        /* Wait for data or return 0 if non-blocking */
        if (file->f_flags & O_NONBLOCK)
            return 0;

        pr_debug("UART Device: Waiting for data to read\n");
        if (wait_event_interruptible(dev->read_queue, dev->rx_count > 0))
            return -ERESTARTSYS;

        spin_lock_irqsave(&dev->rx_lock, flags);
        available = dev->rx_count;
    }

    /* Calculate bytes to read */
    bytes_read = (available < count) ? available : count;

    /* Copy data to user space */
    if (copy_to_user(buf, dev->rx_buffer, bytes_read)) {
        spin_unlock_irqrestore(&dev->rx_lock, flags);
        pr_err("UART Device: Failed to copy data to user space\n");
        return -EFAULT;
    }

    /* Update RX buffer */
    if (available > bytes_read) {
        memmove(dev->rx_buffer, dev->rx_buffer + bytes_read, available - bytes_read);
        dev->rx_count = available - bytes_read;
    } else {
        dev->rx_count = 0;
    }

    spin_unlock_irqrestore(&dev->rx_lock, flags);

    pr_debug("UART Device: Read %zd bytes\n", bytes_read);
    return bytes_read;
}

/*
 * uart_write - Write data to UART device
 * @file: file structure
 * @buf: user space buffer
 * @count: number of bytes to write
 * @ppos: file position pointer
 * Return: number of bytes written or negative error code
 */
static ssize_t uart_write(struct file *file, const char __user *buf, size_t count, loff_t *ppos)
{
    uart_device_t *dev = (uart_device_t *)file->private_data;
    unsigned long flags;
    ssize_t bytes_written = 0;

    pr_debug("UART Device: Write called, count=%zu\n", count);

    if (count == 0)
        return 0;

    if (count > UART_BUFFER_SIZE)
        count = UART_BUFFER_SIZE;

    spin_lock_irqsave(&dev->tx_lock, flags);

    /* Copy data from user space */
    if (copy_from_user(dev->tx_buffer, buf, count)) {
        spin_unlock_irqrestore(&dev->tx_lock, flags);
        pr_err("UART Device: Failed to copy data from user space\n");
        return -EFAULT;
    }

    bytes_written = count;
    dev->tx_count += bytes_written;

    spin_unlock_irqrestore(&dev->tx_lock, flags);

    pr_debug("UART Device: Wrote %zd bytes\n", bytes_written);
    pr_debug("UART Device: Data written: %.*s\n", (int)bytes_written, dev->tx_buffer);

    return bytes_written;
}

/*
 * uart_ioctl - IOCTL operations
 * @file: file structure
 * @cmd: IOCTL command
 * @arg: argument
 * Return: 0 on success or negative error code
 */
static long uart_ioctl(struct file *file, unsigned int cmd, unsigned long arg)
{
    uart_device_t *dev = (uart_device_t *)file->private_data;
    int ret = 0;
    unsigned int val;

    pr_debug("UART Device: IOCTL called with cmd=%u\n", cmd);

    switch (cmd) {
    case UART_GET_BAUD_RATE:
        if (copy_to_user((unsigned int __user *)arg, &dev->baud_rate, sizeof(unsigned int)))
            return -EFAULT;
        break;

    case UART_SET_BAUD_RATE:
        if (copy_from_user(&val, (unsigned int __user *)arg, sizeof(unsigned int)))
            return -EFAULT;
        if (val < 300 || val > 115200) {
            pr_err("UART Device: Invalid baud rate: %u\n", val);
            return -EINVAL;
        }
        dev->baud_rate = val;
        pr_info("UART Device: Baud rate set to %u\n", dev->baud_rate);
        break;

    case UART_GET_DATA_BITS:
        if (copy_to_user((unsigned int __user *)arg, &dev->data_bits, sizeof(unsigned int)))
            return -EFAULT;
        break;

    case UART_SET_DATA_BITS:
        if (copy_from_user(&val, (unsigned int __user *)arg, sizeof(unsigned int)))
            return -EFAULT;
        if (val < 5 || val > 8) {
            pr_err("UART Device: Invalid data bits: %u\n", val);
            return -EINVAL;
        }
        dev->data_bits = val;
        pr_info("UART Device: Data bits set to %u\n", dev->data_bits);
        break;

    default:
        pr_warn("UART Device: Unknown IOCTL command: %u\n", cmd);
        return -ENOTTY;
    }

    return ret;
}

/*
 * uart_init - Module initialization
 * Return: 0 on success, negative error code on failure
 */
static int __init uart_init(void)
{
    int ret = 0;

    pr_info("UART Device Driver: Initializing module\n");

    /* Allocate character device number */
    ret = alloc_chrdev_region(&device_number, 0, UART_DEVICE_COUNT, DEVICE_NAME);
    if (ret < 0) {
        pr_err("UART Device Driver: Failed to allocate device number\n");
        return ret;
    }

    pr_info("UART Device Driver: Allocated device number: major=%d, minor=%d\n",
            MAJOR(device_number), MINOR(device_number));

    /* Create device class */
    uart_class = class_create(THIS_MODULE, CLASS_NAME);
    if (IS_ERR(uart_class)) {
        pr_err("UART Device Driver: Failed to create device class\n");
        unregister_chrdev_region(device_number, UART_DEVICE_COUNT);
        return PTR_ERR(uart_class);
    }

    /* Initialize device structure */
    spin_lock_init(&uart_dev.tx_lock);
    spin_lock_init(&uart_dev.rx_lock);
    init_waitqueue_head(&uart_dev.read_queue);
    init_waitqueue_head(&uart_dev.write_queue);
    uart_dev.baud_rate = 115200;
    uart_dev.data_bits = 8;
    uart_dev.stop_bits = 1;
    uart_dev.parity = 'N';
    uart_dev.rx_count = 0;
    uart_dev.tx_count = 0;
    uart_dev.is_open = 0;

    /* Initialize cdev */
    cdev_init(&uart_dev.cdev, &uart_fops);
    uart_dev.cdev.owner = THIS_MODULE;

    /* Add cdev to system */
    ret = cdev_add(&uart_dev.cdev, device_number, 1);
    if (ret < 0) {
        pr_err("UART Device Driver: Failed to add cdev to system\n");
        class_destroy(uart_class);
        unregister_chrdev_region(device_number, UART_DEVICE_COUNT);
        return ret;
    }

    /* Create device */
    uart_dev.device = device_create(uart_class, NULL, device_number, NULL, DEVICE_NAME);
    if (IS_ERR(uart_dev.device)) {
        pr_err("UART Device Driver: Failed to create device\n");
        cdev_del(&uart_dev.cdev);
        class_destroy(uart_class);
        unregister_chrdev_region(device_number, UART_DEVICE_COUNT);
        return PTR_ERR(uart_dev.device);
    }

    pr_info("UART Device Driver: Module initialized successfully\n");
    pr_info("UART Device Driver: Device created at /dev/uart_dev\n");

    return 0;
}

/*
 * uart_exit - Module cleanup
 */
static void __exit uart_exit(void)
{
    pr_info("UART Device Driver: Cleaning up module\n");

    /* Remove device */
    device_destroy(uart_class, device_number);

    /* Remove cdev */
    cdev_del(&uart_dev.cdev);

    /* Destroy class */
    class_destroy(uart_class);

    /* Unregister device number */
    unregister_chrdev_region(device_number, UART_DEVICE_COUNT);

    pr_info("UART Device Driver: Module cleanup completed\n");
}

module_init(uart_init);
module_exit(uart_exit);
