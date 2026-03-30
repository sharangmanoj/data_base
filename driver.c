/*
 * PRODUCTION-GRADE CHARACTER DEVICE DRIVER
 * 
 * Architecture: x86, x64
 * Kernel: 6.8+ (no deprecated APIs)
 * 
 * This driver implements a character device with:
 * - Proper module lifecycle management
 * - Internal kernel buffer with mutex synchronization
 * - Full file operations (read, write, ioctl, poll, llseek)
 * - Modern kernel APIs only
 * - Comprehensive error handling
 * - Safe cleanup paths
 * 
 * License: GPL v2
 */

#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/init.h>
#include <linux/cdev.h>
#include <linux/fs.h>
#include <linux/device.h>
#include <linux/uaccess.h>
#include <linux/mutex.h>
#include <linux/slab.h>
#include <linux/poll.h>
#include <linux/wait.h>
#include <linux/errno.h>

/* =========================================================================
 * MODULE METADATA
 * ========================================================================= */

MODULE_AUTHOR("Linux Kernel Engineer");
MODULE_DESCRIPTION("Reverse string character device driver for Linux 6.8+");
MODULE_LICENSE("GPL v2");
MODULE_VERSION("1.0.0");

/* =========================================================================
 * IOCTL COMMAND DEFINITIONS
 * ========================================================================= */

/*
 * Magic number to prevent accidental misuse of ioctl
 * Must be unique in your organization/project
 */
#define CHAR_DRIVER_MAGIC 0xCD

/* 
 * Ioctl commands using _IO() macro family for type safety
 * These are defined using modern kernel macros:
 * _IO(type, nr)           - no data transfer
 * _IOR(type, nr, size)    - read from device
 * _IOW(type, nr, size)    - write to device
 * _IOWR(type, nr, size)   - read and write
 */

#define IOCTL_CLEAR_BUFFER      _IO(CHAR_DRIVER_MAGIC, 1)
#define IOCTL_GET_BUFFER_SIZE   _IOR(CHAR_DRIVER_MAGIC, 2, size_t)
#define IOCTL_GET_BUFFER_CONTENT _IOR(CHAR_DRIVER_MAGIC, 3, char*)

/* =========================================================================
 * DEVICE CONFIGURATION AND CONSTANTS
 * ========================================================================= */

/* Device name and node info */
#define DEVICE_NAME "revstr"
#define CLASS_NAME "revstr_class"
#define DEVICE_COUNT 1

/*
 * Buffer size: 4KB is reasonable for demonstration
 * In production, tune based on your use case
 * Typical ranges: 4KB-64KB for buffered I/O drivers
 */
#define KERNEL_BUFFER_SIZE 4096

/* =========================================================================
 * DRIVER PRIVATE DATA STRUCTURE
 * ========================================================================= */

/*
 * Encapsulates all device-specific data.
 * In multi-device scenarios, each device instance gets its own structure.
 * This pattern is scalable and follows Linux kernel conventions.
 */
struct char_driver_dev {
	/* Character device registration */
	dev_t dev_number;               /* Major and minor device numbers */
	struct cdev cdev;               /* Kernel character device structure */
	struct class *device_class;     /* Device class for /sys/class */
	struct device *device;          /* Device structure */

	/* Internal buffer management */
	char *kernel_buffer;            /* Kernel-space buffer */
	size_t buffer_len;              /* Current data length in buffer */
	size_t read_offset;             /* Track read position for llseek */

	/* Synchronization primitives */
	struct mutex buffer_lock;       /* Protects buffer access */
	wait_queue_head_t read_queue;   /* For blocking reads */
	wait_queue_head_t write_queue;  /* For blocking writes */

	/* Usage tracking */
	int open_count;                 /* Track number of open file descriptors */
};

/* Global driver instance */
static struct char_driver_dev driver_dev;

/* =========================================================================
 * FILE OPERATIONS: OPEN
 * ========================================================================= */

/*
 * Open handler - called when userspace opens /dev/char_driver
 * 
 * Responsibilities:
 * - Validate access permissions
 * - Initialize per-open state
 * - Synchronize with other opens
 * - Return 0 on success, negative errno on failure
 */
static int char_driver_open(struct inode *inode, struct file *file)
{
	pr_info("revstr: open() called\n");

	/* Store device structure in file->private_data for use in other ops */
	file->private_data = &driver_dev;

	/* Increment open count atomically */
	mutex_lock(&driver_dev.buffer_lock);
	driver_dev.open_count++;
	pr_debug("revstr: open_count = %d\n", driver_dev.open_count);
	mutex_unlock(&driver_dev.buffer_lock);

	return 0;
}

/* =========================================================================
 * FILE OPERATIONS: RELEASE
 * ========================================================================= */

/*
 * Release handler - called when userspace closes the file descriptor
 * 
 * Note: This may not be called immediately on close() in userspace
 * if other file descriptors refer to the same file description.
 * Only called when the last reference is closed.
 */
static int char_driver_release(struct inode *inode, struct file *file)
{
	struct char_driver_dev *dev = file->private_data;

	pr_info("revstr: release() called\n");

	if (!dev) {
		pr_err("revstr: release() - dev is NULL\n");
		return -ENODEV;
	}

	/* Decrement open count and clean up if needed */
	mutex_lock(&dev->buffer_lock);
	dev->open_count--;
	pr_debug("revstr: open_count = %d after release\n", dev->open_count);
	
	/* Wake up any blocked readers/writers */
	wake_up_interruptible(&dev->read_queue);
	wake_up_interruptible(&dev->write_queue);
	
	mutex_unlock(&dev->buffer_lock);

	return 0;
}

/* =========================================================================
 * FILE OPERATIONS: READ
 * ========================================================================= */

/*
 * Read handler - copy kernel buffer data to userspace
 * 
 * Features:
 * - Synchronization with mutex
 * - Proper bounds checking
 * - Respects current file position (f_pos)
 * - Returns bytes read, 0 on EOF, negative errno on error
 */
static ssize_t char_driver_read(struct file *file, char __user *user_buf,
				 size_t count, loff_t *f_pos)
{
	struct char_driver_dev *dev = file->private_data;
	ssize_t bytes_to_read;
	int ret;

	if (!dev || !user_buf) {
		pr_err("revstr: read() - invalid parameters\n");
		return -EINVAL;
	}

	/* Acquire lock to protect buffer */
	ret = mutex_lock_interruptible(&dev->buffer_lock);
	if (ret) {
		pr_debug("revstr: read() - interrupted while waiting for lock\n");
		return -ERESTARTSYS;
	}

	/* Check if we're past the end of valid data */
	if (*f_pos >= dev->buffer_len) {
		pr_debug("revstr: read() - EOF (pos=%lld, len=%zu)\n",
			 *f_pos, dev->buffer_len);
		mutex_unlock(&dev->buffer_lock);
		return 0;  /* EOF */
	}

	/* Calculate how much data we can read */
	bytes_to_read = min(count, dev->buffer_len - (size_t)*f_pos);

	pr_debug("revstr: read() - reading %zd bytes from offset %lld\n",
		 bytes_to_read, *f_pos);

	/* Copy kernel buffer to userspace - this can fault and block */
	if (copy_to_user(user_buf, dev->kernel_buffer + *f_pos, bytes_to_read)) {
		/*
		 * copy_to_user() failed - likely invalid userspace pointer
		 * Don't update f_pos on error
		 */
		pr_err("revstr: read() - copy_to_user() failed\n");
		mutex_unlock(&dev->buffer_lock);
		return -EFAULT;
	}

	/* Update file position on successful read */
	*f_pos += bytes_to_read;

	mutex_unlock(&dev->buffer_lock);

	pr_debug("revstr: read() - success: read %zd bytes\n", bytes_to_read);
	return bytes_to_read;
}

/* =========================================================================
 * FILE OPERATIONS: WRITE
 * ========================================================================= */

/*
 * Write handler - copy userspace data into kernel buffer
 * 
 * Features:
 * - Synchronization with mutex
 * - Overwrite semantics (discards previous buffer)
 * - Proper bounds checking on large writes
 * - Returns bytes written, negative errno on error
 */
static ssize_t char_driver_write(struct file *file, const char __user *user_buf,
				  size_t count, loff_t *f_pos)
{
	struct char_driver_dev *dev = file->private_data;
	ssize_t bytes_to_write;
	int ret;

	if (!dev || !user_buf) {
		pr_err("revstr: write() - invalid parameters\n");
		return -EINVAL;
	}

	/* Determine how many bytes we can accept safely */
	bytes_to_write = min(count, (size_t)KERNEL_BUFFER_SIZE);

	/* Acquire lock to protect buffer */
	ret = mutex_lock_interruptible(&dev->buffer_lock);
	if (ret) {
		pr_debug("revstr: write() - interrupted while waiting for lock\n");
		return -ERESTARTSYS;
	}

	if (count > KERNEL_BUFFER_SIZE) {
		pr_warn("revstr: write() - truncating %zu bytes to %zu bytes\n",
			count, bytes_to_write);
	}

	pr_debug("revstr: write() - copying %zd bytes from userspace\n", bytes_to_write);

	/* Copy userspace data into kernel buffer */
	if (copy_from_user(dev->kernel_buffer, user_buf, bytes_to_write)) {
		pr_err("revstr: write() - copy_from_user() failed\n");
		mutex_unlock(&dev->buffer_lock);
		return -EFAULT;
	}

	/* Reverse the byte sequence in place */
	for (size_t i = 0; i < (size_t)bytes_to_write / 2; ++i) {
		char tmp = dev->kernel_buffer[i];
		dev->kernel_buffer[i] = dev->kernel_buffer[bytes_to_write - 1 - i];
		dev->kernel_buffer[bytes_to_write - 1 - i] = tmp;
	}

	/* Update buffer state */
	dev->buffer_len = bytes_to_write;
	dev->read_offset = 0;

	pr_debug("revstr: write() - wrote %zd bytes, buffer_len=%zu\n",
		 bytes_to_write, dev->buffer_len);

	/* Wake up readers waiting on the read queue */
	wake_up_interruptible(&dev->read_queue);

	mutex_unlock(&dev->buffer_lock);

	/* Update file position for consistency */
	*f_pos += bytes_to_write;

	return bytes_to_write;
}

/* =========================================================================
 * FILE OPERATIONS: LLSEEK (Long Seek)
 * ========================================================================= */

/*
 * Seek handler - implement seek semantics for buffer
 * 
 * Supported modes:
 * - SEEK_SET: absolute position from start
 * - SEEK_CUR: relative and current position
 * - SEEK_END: relative to end of buffer
 * 
 * This demonstrates llseek for a buffered device.
 * Returns the new file position, or negative errno on error.
 */
static loff_t char_driver_llseek(struct file *file, loff_t offset, int whence)
{
	struct char_driver_dev *dev = file->private_data;
	loff_t new_pos;

	if (!dev) {
		pr_err("revstr: llseek() - dev is NULL\n");
		return -ENODEV;
	}

	/* Lock to protect buffer_len read */
	mutex_lock(&dev->buffer_lock);

	switch (whence) {
	case SEEK_SET:
		/* Absolute position */
		new_pos = offset;
		break;

	case SEEK_CUR:
		/* Relative to current position */
		new_pos = file->f_pos + offset;
		break;

	case SEEK_END:
		/* Relative to end of buffer */
		new_pos = (loff_t)dev->buffer_len + offset;
		break;

	default:
		pr_warn("revstr: llseek() - invalid whence: %d\n", whence);
		mutex_unlock(&dev->buffer_lock);
		return -EINVAL;
	}

	/* Validate new position */
	if (new_pos < 0 || new_pos > (loff_t)dev->buffer_len) {
		pr_warn("revstr: llseek() - seek out of bounds: %lld\n", new_pos);
		mutex_unlock(&dev->buffer_lock);
		return -EINVAL;
	}

	pr_debug("revstr: llseek() - whence=%d, offset=%lld, new_pos=%lld\n",
		 whence, offset, new_pos);

	mutex_unlock(&dev->buffer_lock);

	/* Update and return new position */
	file->f_pos = new_pos;
	return new_pos;
}

/* =========================================================================
 * FILE OPERATIONS: POLL (SELECT/POLL)
 * ========================================================================= */

/*
 * Poll handler - implement select()/poll()/epoll() semantics
 * 
 * Informs userspace when device is readable/writable:
 * - POLLIN/POLLRDNORM: data available to read
 * - POLLOUT/POLLWRNORM: device ready to accept write
 * 
 * This is essential for non-blocking I/O and multiplexed I/O.
 * Returns bitmask of ready conditions.
 */
static __poll_t char_driver_poll(struct file *file, poll_table *wait)
{
	struct char_driver_dev *dev = file->private_data;
	__poll_t mask = 0;

	if (!dev) {
		pr_err("revstr: poll() - dev is NULL\n");
		return POLLERR;
	}

	pr_debug("revstr: poll() called\n");

	/*
	 * Register waiters on our wait queues
	 * poll_wait() doesn't sleep, just registers interest
	 */
	poll_wait(file, &dev->read_queue, wait);
	poll_wait(file, &dev->write_queue, wait);

	/* Check current state without blocking */
	mutex_lock(&dev->buffer_lock);

	/*
	 * Readable if we have data in buffer
	 * POLLRDNORM: normal read data available
	 */
	if (dev->buffer_len > 0) {
		mask |= POLLIN | POLLRDNORM;
		pr_debug("revstr: poll() - readable (buffer_len=%zu)\n",
			 dev->buffer_len);
	}

	/*
	 * Always writable for this simple driver
	 * In real drivers, check if hardware/buffer is ready
	 * POLLWRNORM: normal write space available
	 * POLLOUT: synonym for POLLWRNORM
	 */
	mask |= POLLOUT | POLLWRNORM;

	mutex_unlock(&dev->buffer_lock);

	return mask;
}

/* =========================================================================
 * FILE OPERATIONS: UNLOCKED_IOCTL
 * ========================================================================= */

/*
 * Ioctl handler - command interface to device
 * 
 * Uses unlocked_ioctl() - requires caller to handle locking appropriately.
 * For character drivers, this is the standard approach since Linux 2.6.36.
 * 
 * Modern kernels deprecated the old "ioctl" callback.
 * 
 * Supported commands:
 * - IOCTL_CLEAR_BUFFER: Reset buffer to empty
 * - IOCTL_GET_BUFFER_SIZE: Return current buffer size
 * - IOCTL_GET_BUFFER_CONTENT: Copy buffer to userspace
 */
static long char_driver_unlocked_ioctl(struct file *file, unsigned int cmd,
				       unsigned long arg)
{
	struct char_driver_dev *dev = file->private_data;
	size_t buffer_size;
	int ret;

	if (!dev) {
		pr_err("revstr: ioctl() - dev is NULL\n");
		return -ENODEV;
	}

	pr_debug("revstr: ioctl() - cmd=0x%X, arg=0x%lX\n", cmd, arg);

	/*
	 * Validate magic number to catch programming errors
	 * This prevents accidental misuse of ioctl commands
	 */
	if (_IOC_TYPE(cmd) != CHAR_DRIVER_MAGIC) {
		pr_err("revstr: ioctl() - invalid magic: expected 0x%X, got 0x%X\n",
		       CHAR_DRIVER_MAGIC, _IOC_TYPE(cmd));
		return -ENOTTY;  /* Standard error for invalid ioctl */
	}

	switch (cmd) {
	case IOCTL_CLEAR_BUFFER:
		pr_info("revstr: ioctl(CLEAR_BUFFER) called\n");
		ret = mutex_lock_interruptible(&dev->buffer_lock);
		if (ret)
			return -ERESTARTSYS;

		dev->buffer_len = 0;
		dev->read_offset = 0;

		/* Wake up readers so they know buffer is now empty */
		wake_up_interruptible(&dev->read_queue);

		mutex_unlock(&dev->buffer_lock);
		return 0;

	case IOCTL_GET_BUFFER_SIZE:
		pr_info("revstr: ioctl(GET_BUFFER_SIZE) called\n");
		
		/* Lock while reading buffer_len */
		mutex_lock(&dev->buffer_lock);
		buffer_size = dev->buffer_len;
		mutex_unlock(&dev->buffer_lock);

		/*
		 * Copy result to userspace
		 * arg points to userspace size_t variable
		 */
		if (copy_to_user((size_t __user *)arg, &buffer_size, sizeof(size_t))) {
			pr_err("revstr: ioctl(GET_BUFFER_SIZE) - copy_to_user failed\n");
			return -EFAULT;
		}

		pr_debug("revstr: ioctl(GET_BUFFER_SIZE) - size=%zu\n", buffer_size);
		return 0;

	case IOCTL_GET_BUFFER_CONTENT:
		pr_info("revstr: ioctl(GET_BUFFER_CONTENT) called\n");

		ret = mutex_lock_interruptible(&dev->buffer_lock);
		if (ret)
			return -ERESTARTSYS;

		if (dev->buffer_len > 0) {
			if (copy_to_user((char __user *)arg, dev->kernel_buffer,
					 dev->buffer_len)) {
				pr_err("revstr: ioctl(GET_BUFFER_CONTENT) - copy_to_user failed\n");
				mutex_unlock(&dev->buffer_lock);
				return -EFAULT;
			}
		}

		mutex_unlock(&dev->buffer_lock);
		return dev->buffer_len;

	default:
		pr_warn("revstr: ioctl() - unknown command: 0x%X\n", cmd);
		return -ENOTTY;
	}
}

/* =========================================================================
 * FILE OPERATIONS STRUCTURE
 * ========================================================================= */

/*
 * File operations vector - interfaces userspace I/O operations to driver code
 * 
 * Modern pattern (kernel 6.8+):
 * - Use unlocked_ioctl (never old ioctl)
 * - Use read_iter/write_iter for new drivers
 * - For this demonstration, simple read/write is sufficient
 */
static const struct file_operations char_driver_fops = {
	.owner = THIS_MODULE,
	.open = char_driver_open,
	.release = char_driver_release,
	.read = char_driver_read,
	.write = char_driver_write,
	.llseek = char_driver_llseek,
	.poll = char_driver_poll,
	.unlocked_ioctl = char_driver_unlocked_ioctl,
	/* .compat_ioctl handled by kernel automatically if not provided */
};

/* =========================================================================
 * MODULE INITIALIZATION
 * ========================================================================= */

/*
 * Module initialization - called when module is loaded with insmod
 * 
 * Sequence:
 * 1. Allocate device numbers
 * 2. Initialize character device structure
 * 3. Add character device to system
 * 4. Create device class
 * 5. Create device node in /sys/class and /dev
 * 
 * On failure, cleanup is mandatory to avoid resource leaks
 */
static int __init char_driver_init(void)
{
	int ret;

	pr_info("revstr: module initialization starting\n");

	/* Initialize private data structure */
	memset(&driver_dev, 0, sizeof(driver_dev));
	mutex_init(&driver_dev.buffer_lock);
	init_waitqueue_head(&driver_dev.read_queue);
	init_waitqueue_head(&driver_dev.write_queue);
	driver_dev.open_count = 0;

	/* Allocate kernel buffer */
	driver_dev.kernel_buffer = kmalloc(KERNEL_BUFFER_SIZE, GFP_KERNEL);
	if (!driver_dev.kernel_buffer) {
		pr_err("revstr: failed to allocate kernel buffer\n");
		return -ENOMEM;
	}
	pr_debug("revstr: allocated %u byte kernel buffer\n", KERNEL_BUFFER_SIZE);

	/* ================================================================
	 * Step 1: Dynamically allocate device numbers
	 * 
	 * alloc_chrdev_region() requests kernel to assign us major number
	 * and a range of minor numbers starting at 0.
	 * 
	 * Parameters:
	 * - &dev_number: receives allocated (major, minor) packed in dev_t
	 * - 0: first minor number requested
	 * - 1: count of minor numbers requested
	 * - DEVICE_NAME: friendly name (shows in /proc/devices)
	 * ================================================================ */
	ret = alloc_chrdev_region(&driver_dev.dev_number, 0, DEVICE_COUNT, DEVICE_NAME);
	if (ret < 0) {
		pr_err("revstr: failed to allocate device number: %d\n", ret);
		goto err_alloc_chrdev;
	}

	pr_info("revstr: allocated major=%d, minor=%d\n",
		MAJOR(driver_dev.dev_number),
		MINOR(driver_dev.dev_number));

	/* ================================================================
	 * Step 2: Initialize and register character device
	 * 
	 * cdev_init() sets up internal cdev structure with file_operations
	 * cdev_add() registers the device with the kernel
	 * ================================================================ */
	cdev_init(&driver_dev.cdev, &char_driver_fops);
	driver_dev.cdev.owner = THIS_MODULE;

	ret = cdev_add(&driver_dev.cdev, driver_dev.dev_number, DEVICE_COUNT);
	if (ret < 0) {
		pr_err("revstr: failed to add cdev: %d\n", ret);
		goto err_cdev_add;
	}

	pr_debug("revstr: character device added successfully\n");

	/* ================================================================
	 * Step 3: Create device class
	 * 
	 * class_create() creates a new device class in sysfs
	 * This allows udev to auto-create device nodes when device_create() is called
	 * 
	 * Prior to kernel 6.3, class_create() required a THIS_MODULE parameter.
	 * Modern kernels (6.3+) use class_create(name) with no module param.
	 * For compatibility, the macro handles this automatically.
	 * ================================================================ */
	driver_dev.device_class = class_create(CLASS_NAME);
	if (IS_ERR(driver_dev.device_class)) {
		pr_err("revstr: failed to create class\n");
		ret = PTR_ERR(driver_dev.device_class);
		goto err_class_create;
	}

	pr_debug("revstr: device class created\n");

	/* ================================================================
	 * Step 4: Register device with sysfs
	 * 
	 * device_create() creates a device entry under the class
	 * This triggers udev to create the actual /dev node
	 * ================================================================ */
	driver_dev.device = device_create(driver_dev.device_class, NULL,
					   driver_dev.dev_number, NULL, DEVICE_NAME);
	if (IS_ERR(driver_dev.device)) {
		pr_err("revstr: failed to create device\n");
		ret = PTR_ERR(driver_dev.device);
		goto err_device_create;
	}

	pr_info("revstr: device created at /dev/%s\n", DEVICE_NAME);

	pr_info("revstr: module initialization complete\n");
	return 0;

	/* ================================================================
	 * ERROR HANDLING - CLEANUP ON FAILURE
	 * 
	 * Must undo initialization in reverse order
	 * This prevents resource leaks and kernel instability
	 * ================================================================ */

err_device_create:
	class_destroy(driver_dev.device_class);

err_class_create:
	cdev_del(&driver_dev.cdev);

err_cdev_add:
	unregister_chrdev_region(driver_dev.dev_number, DEVICE_COUNT);

err_alloc_chrdev:
	kfree(driver_dev.kernel_buffer);
	driver_dev.kernel_buffer = NULL;

	pr_err("revstr: module initialization failed with code %d\n", ret);
	return ret;
}

/* =========================================================================
 * MODULE EXIT / CLEANUP
 * ========================================================================= */

/*
 * Module cleanup - called when module is unloaded with rmmod
 * 
 * MUST be safe to call even if init failed partially
 * MUST release all acquired resources
 * MUST not crash if unload happens with device still open
 * 
 * Sequence: reverse of init
 */
static void __exit char_driver_exit(void)
{
	pr_info("revstr: module cleanup starting\n");

	/* Remove device from sysfs and trigger /dev node removal */
	if (driver_dev.device) {
		device_destroy(driver_dev.device_class, driver_dev.dev_number);
		pr_debug("revstr: device destroyed\n");
	}

	/* Destroy device class */
	if (driver_dev.device_class) {
		class_destroy(driver_dev.device_class);
		pr_debug("revstr: device class destroyed\n");
	}

	/* Remove character device from system */
	cdev_del(&driver_dev.cdev);
	pr_debug("revstr: cdev deleted\n");

	/* Release device numbers for reuse */
	unregister_chrdev_region(driver_dev.dev_number, DEVICE_COUNT);
	pr_debug("revstr: unregistered chrdev region\n");

	/* Free kernel buffer */
	if (driver_dev.kernel_buffer) {
		kfree(driver_dev.kernel_buffer);
		driver_dev.kernel_buffer = NULL;
		pr_debug("revstr: kernel buffer freed\n");
	}

	pr_info("revstr: module cleanup complete - safe to unload\n");
}

/* =========================================================================
 * MODULE ENTRY POINTS
 * ========================================================================= */

module_init(char_driver_init);
module_exit(char_driver_exit);

/* =========================================================================
 * END OF DRIVER
 * ========================================================================= */
