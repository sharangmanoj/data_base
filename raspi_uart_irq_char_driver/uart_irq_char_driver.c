// SPDX-License-Identifier: GPL-2.0
/*
 * Raspberry Pi UART IRQ-driven character device driver (PL011).
 *
 * Learning goals:
 * - Hardware UART interrupt -> kernel ISR via request_irq()
 * - ISR stores received bytes into an RX circular buffer
 * - read() blocks in user space until RX data is available
 * - write() queues bytes into a TX circular buffer
 * - TX interrupts drain the TX buffer into the UART FIFO
 *
 * NOTE:
 * - This driver directly programs UART MMIO registers for a PL011 UART.
 * - To avoid conflicts, disable the default kernel PL011 driver for the
 *   same UART in your Device Tree (set its node to "status = disabled").
 * - For testing, connect UART TX to UART RX (loopback).
 */

#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/platform_device.h>
#include <linux/of.h>
#include <linux/of_address.h>
#include <linux/of_irq.h>
#include <linux/io.h>
#include <linux/interrupt.h>
#include <linux/fs.h>
#include <linux/cdev.h>
#include <linux/device.h>
#include <linux/wait.h>
#include <linux/uaccess.h>
#include <linux/spinlock.h>
#include <linux/mutex.h>
#include <linux/atomic.h>
#include <linux/slab.h>

/* -------------------- PL011 register offsets & bit definitions -------------------- */
/*
 * These values are taken from public PL010/PL011 header references (e.g. u-boot).
 * They are relative to the UART MMIO base address from Device Tree "reg".
 */
#define UART_PL01x_DR		0x00
#define UART_PL01x_FR		0x18

#define UART_PL011_IBRD		0x24
#define UART_PL011_FBRD		0x28
#define UART_PL011_LCRH		0x2C
#define UART_PL011_CR		0x30
#define UART_PL011_IMSC		0x38
#define UART_PL011_RIS		0x3C
#define UART_PL011_MIS		0x40
#define UART_PL011_ICR		0x44

#define UART_PL011_LCRH_FEN	(1 << 4)
#define UART_PL011_LCRH_WLEN_8	(3 << 5)

#define UART_PL011_CR_UARTEN	(1 << 0)
#define UART_PL011_CR_RXE		(1 << 9)
#define UART_PL011_CR_TXE		(1 << 8)

/* Interrupt mask bits (same bit positions used in IMSC and MIS/RIS/ICR) */
#define UART_PL011_IMSC_RXIM	(1 << 4)
#define UART_PL011_IMSC_TXIM	(1 << 5)

/* Flag bits (FR register) */
#define UART_PL01x_FR_RXFE	(1 << 4) /* RX FIFO empty */
#define UART_PL01x_FR_TXFF	(1 << 5) /* TX FIFO full */

/* Buffer sizes:
 * We use power-of-two sizes so wrap-around is cheap (index & MASK).
 * Effective capacity is BUF_SIZE-1 (so that head==tail means empty).
 */
#define RX_BUF_SIZE	1024
#define TX_BUF_SIZE	1024
#define RX_MASK		(RX_BUF_SIZE - 1)
#define TX_MASK		(TX_BUF_SIZE - 1)

struct uart_circ_buf {
	char buf[RX_BUF_SIZE]; /* For RX we use RX_BUF_SIZE. For TX we use TX_BUF_SIZE via casts. */
	unsigned int head;
	unsigned int tail;
};

/* We keep RX and TX as separate types to keep indices and masking consistent. */
struct uart_rx_buf {
	char buf[RX_BUF_SIZE];
	unsigned int head;
	unsigned int tail;
	unsigned long overruns;
};

struct uart_tx_buf {
	char buf[TX_BUF_SIZE];
	unsigned int head;
	unsigned int tail;
};

struct uart_irq_dev {
	void __iomem *base;
	int irq;

	/* Char device state */
	dev_t devt;
	struct cdev cdev;
	struct device *device;

	/* UART configuration */
	u32 uart_clk_hz;
	u32 baud_rate;

	/* Synchronization & blocking */
	spinlock_t lock; /* protects rx/tx buffers and imsc state */
	wait_queue_head_t read_wq;
	wait_queue_head_t write_wq;

	/* RX/TX circular buffers */
	struct uart_rx_buf rx;
	struct uart_tx_buf tx;

	/* Track which UART interrupts are enabled (programmed into IMSC). */
	bool tx_irq_enabled;
};

static struct class *uart_irq_class;
static DEFINE_MUTEX(uart_irq_class_lock);
static atomic_t uart_irq_instance = ATOMIC_INIT(0);

/* Module params for learning/testing */
static u32 default_uart_clk_hz = 48000000; /* PL011 UART clock on many Pi configurations */
module_param(default_uart_clk_hz, uint, 0644);
MODULE_PARM_DESC(default_uart_clk_hz, "UART clock frequency (Hz) if not provided by DT");

static u32 default_baud_rate = 115200;
module_param(default_baud_rate, uint, 0644);
MODULE_PARM_DESC(default_baud_rate, "Baud rate if not provided by DT");

static bool txbuf_empty(struct uart_tx_buf *b)
{
	return b->head == b->tail;
}

static bool rxbuf_empty(struct uart_rx_buf *b)
{
	return b->head == b->tail;
}

static bool txbuf_full(struct uart_tx_buf *b)
{
	/* Full when advancing head would collide with tail */
	unsigned int next = (b->head + 1) & TX_MASK;
	return next == b->tail;
}

static bool rxbuf_full(struct uart_rx_buf *b)
{
	unsigned int next = (b->head + 1) & RX_MASK;
	return next == b->tail;
}

static unsigned int rxbuf_used(struct uart_rx_buf *b)
{
	return (b->head - b->tail) & RX_MASK;
}

static unsigned int txbuf_used(struct uart_tx_buf *b)
{
	return (b->head - b->tail) & TX_MASK;
}

static unsigned int txbuf_free(struct uart_tx_buf *b)
{
	/* Effective capacity is TX_BUF_SIZE - 1 */
	return (TX_BUF_SIZE - 1) - txbuf_used(b);
}

static void rxbuf_push(struct uart_rx_buf *b, char c)
{
	/* If full, drop the oldest byte by advancing tail. */
	if (rxbuf_full(b)) {
		b->tail = (b->tail + 1) & RX_MASK;
		b->overruns++;
	}
	b->buf[b->head] = c;
	b->head = (b->head + 1) & RX_MASK;
}

static char txbuf_pop(struct uart_tx_buf *b)
{
	char c = b->buf[b->tail];
	b->tail = (b->tail + 1) & TX_MASK;
	return c;
}

static bool txbuf_try_push(struct uart_tx_buf *b, char c)
{
	if (txbuf_full(b))
		return false;
	b->buf[b->head] = c;
	b->head = (b->head + 1) & TX_MASK;
	return true;
}

static void pl011_set_baudrate(struct uart_irq_dev *d)
{
	/*
	 * PL011 baudrate equation:
	 *   Baud = UARTCLK / (16 * (IBRD + FBRD/64))
	 *
	 * We compute the combined divisor scaled by 64:
	 *   div_total = (UARTCLK * 64) / (16 * Baud) = UARTCLK * 4 / Baud
	 *
	 * Then:
	 *   IBRD = div_total / 64
	 *   FBRD = div_total % 64
	 *
	 * We add Baud/2 before division for rounding to nearest.
	 */
	/*
	 * div_total is (UARTCLK * 4) / baud, but we apply rounding-to-nearest
	 * by adding baud/2 before division.
	 */
	u64 div_total = (u64)d->uart_clk_hz * 4ULL;
	div_total = (div_total + (u64)d->baud_rate / 2ULL) / (u64)d->baud_rate;

	u32 ibrd = div_total / 64;
	u32 fbrd = div_total % 64;

	writel(ibrd, d->base + UART_PL011_IBRD);
	writel(fbrd, d->base + UART_PL011_FBRD);
}

static void pl011_disable_all_irqs(struct uart_irq_dev *d)
{
	/* Disable all PL011 interrupts for this device. */
	writel(0, d->base + UART_PL011_IMSC);
	d->tx_irq_enabled = false;
}

static void pl011_enable_rx_irq(struct uart_irq_dev *d)
{
	/* RX interrupts enabled; TX interrupts depends on buffer state. */
	u32 imsc = UART_PL011_IMSC_RXIM;
	if (d->tx_irq_enabled)
		imsc |= UART_PL011_IMSC_TXIM;
	writel(imsc, d->base + UART_PL011_IMSC);
}

static void pl011_uart_enable(struct uart_irq_dev *d)
{
	/* UARTenable + TXenable + RXenable */
	writel(UART_PL011_CR_UARTEN | UART_PL011_CR_RXE | UART_PL011_CR_TXE, d->base + UART_PL011_CR);
}

static void pl011_uart_disable(struct uart_irq_dev *d)
{
	/* Disable UART. Leave memory-mapped registers as-is. */
	writel(0, d->base + UART_PL011_CR);
}

static void pl011_uart_config(struct uart_irq_dev *d)
{
	u32 lcrh;

	/* Program baud and line control while UART is disabled. */
	pl011_set_baudrate(d);

	lcrh = UART_PL011_LCRH_WLEN_8 | UART_PL011_LCRH_FEN;
	writel(lcrh, d->base + UART_PL011_LCRH);

	/* Clear pending interrupts if any (best-effort). */
	writel(UART_PL011_IMSC_RXIM | UART_PL011_IMSC_TXIM, d->base + UART_PL011_ICR);
}

static irqreturn_t uart_irq_handler(int irq, void *dev_id)
{
	struct uart_irq_dev *d = dev_id;
	u32 mis;

	/*
	 * MIS = "Masked Interrupt Status". We read it to know which interrupt(s)
	 * are currently active. This is a typical pattern:
	 *   ISR: read status -> handle source(s) -> clear -> return.
	 */
	mis = readl(d->base + UART_PL011_MIS);
	if (!(mis & (UART_PL011_IMSC_RXIM | UART_PL011_IMSC_TXIM)))
		return IRQ_NONE;

	/* RX path: drain RX FIFO into our circular buffer */
	if (mis & UART_PL011_IMSC_RXIM) {
		unsigned long flags;
		bool was_empty;
		int safety = 0;

		/* Track whether buffer was empty before adding new bytes */
		spin_lock_irqsave(&d->lock, flags);
		was_empty = rxbuf_empty(&d->rx);
		spin_unlock_irqrestore(&d->lock, flags);

		/* Drain until RX FIFO is empty */
		while (safety++ < 256) {
			u32 fr = readl(d->base + UART_PL01x_FR);
			if (fr & UART_PL01x_FR_RXFE)
				break;

			/* Read one byte from DR (lower 8 bits are data). */
			char c = (char)(readl(d->base + UART_PL01x_DR) & 0xFF);

			spin_lock_irqsave(&d->lock, flags);
			rxbuf_push(&d->rx, c);
			spin_unlock_irqrestore(&d->lock, flags);
		}

		/* Clear RX interrupt condition */
		writel(UART_PL011_IMSC_RXIM, d->base + UART_PL011_ICR);

		/* Wake up user space if we transitioned from empty -> non-empty */
		if (was_empty)
			wake_up_interruptible(&d->read_wq);
	}

	/* TX path: fill TX FIFO from our TX circular buffer */
	if (mis & UART_PL011_IMSC_TXIM) {
		int safety = 0;

		while (safety++ < 256) {
			u32 fr = readl(d->base + UART_PL01x_FR);
			if (fr & UART_PL01x_FR_TXFF)
				break;

			/* Pop one byte from TX buffer */
			spin_lock(&d->lock);
			if (txbuf_empty(&d->tx)) {
				spin_unlock(&d->lock);
				break;
			}
			/* Pop oldest queued byte */
			char c = txbuf_pop(&d->tx);
			spin_unlock(&d->lock);

			/* Write to UART TX FIFO */
			writel((u32)c, d->base + UART_PL01x_DR);
		}

		/* Clear TX interrupt */
		writel(UART_PL011_IMSC_TXIM, d->base + UART_PL011_ICR);

		/*
		 * If TX buffer drained, disable TX interrupt to avoid
		 * interrupt storms (only RX interrupts remain enabled).
		 */
		spin_lock(&d->lock);
		if (txbuf_empty(&d->tx)) {
			d->tx_irq_enabled = false;
			pl011_enable_rx_irq(d);
		}
		spin_unlock(&d->lock);

		/* Writers may be blocked waiting for TX buffer space */
		wake_up_interruptible(&d->write_wq);
	}

	return IRQ_HANDLED;
}

static int uart_irq_open(struct inode *inode, struct file *file)
{
	struct uart_irq_dev *d = container_of(inode->i_cdev, struct uart_irq_dev, cdev);
	file->private_data = d;
	return 0;
}

static int uart_irq_release(struct inode *inode, struct file *file)
{
	return 0;
}

static ssize_t uart_irq_read(struct file *file, char __user *buf, size_t len, loff_t *ppos)
{
	struct uart_irq_dev *d = file->private_data;
	size_t copied = 0;

	if (len == 0)
		return 0;

	/*
	 * Block until at least one byte is available or a signal arrives.
	 * This makes read() behave like a typical stream device.
	 */
	if (wait_event_interruptible(d->read_wq, rxbuf_used(&d->rx) > 0))
		return -ERESTARTSYS;

	/* Copy out up to @len bytes */
	while (copied < len) {
		char c;
		unsigned long flags;

		spin_lock_irqsave(&d->lock, flags);
		if (rxbuf_empty(&d->rx)) {
			spin_unlock_irqrestore(&d->lock, flags);
			break;
		}
		c = d->rx.buf[d->rx.tail];
		d->rx.tail = (d->rx.tail + 1) & RX_MASK;
		spin_unlock_irqrestore(&d->lock, flags);

		if (put_user(c, buf + copied))
			return -EFAULT;

		copied++;
	}

	return copied;
}

static ssize_t uart_irq_write(struct file *file, const char __user *buf, size_t len, loff_t *ppos)
{
	struct uart_irq_dev *d = file->private_data;
	size_t copied = 0;
	char tmp[64];

	while (copied < len) {
		size_t remaining = len - copied;
		size_t chunk = min(remaining, sizeof(tmp));
		unsigned long flags;

		/* Wait until TX buffer has space for at least 1 byte */
		if (wait_event_interruptible(d->write_wq, txbuf_free(&d->tx) > 0))
			return -ERESTARTSYS;

		spin_lock_irqsave(&d->lock, flags);
		/* Re-check free space under the lock */
		size_t free_now = txbuf_free(&d->tx);
		if (free_now == 0) {
			spin_unlock_irqrestore(&d->lock, flags);
			continue;
		}
		if (chunk > free_now)
			chunk = free_now;

		spin_unlock_irqrestore(&d->lock, flags);

		/* Copy from user to kernel temp buffer */
		if (copy_from_user(tmp, buf + copied, chunk))
			return -EFAULT;

		/* Enqueue into TX circular buffer */
		{
			size_t i;
			size_t enqueued = 0;
			spin_lock_irqsave(&d->lock, flags);
			for (i = 0; i < chunk; i++) {
				if (!txbuf_try_push(&d->tx, tmp[i]))
					break;
				enqueued++;
			}
			/* If we queued anything, ensure TX interrupts are enabled */
			if (enqueued > 0 && !txbuf_empty(&d->tx)) {
				d->tx_irq_enabled = true;
				pl011_enable_rx_irq(d);
			}
			spin_unlock_irqrestore(&d->lock, flags);

			/* Enqueued byte count may be smaller if another writer filled the buffer. */
			copied += enqueued;
		}
	}

	return copied;
}

static const struct file_operations uart_irq_fops = {
	.owner = THIS_MODULE,
	.open = uart_irq_open,
	.release = uart_irq_release,
	.read = uart_irq_read,
	.write = uart_irq_write,
	.llseek = no_llseek,
};

static int uart_irq_char_probe(struct platform_device *pdev)
{
	struct uart_irq_dev *d;
	struct resource *res;
	int irq;
	u32 uart_clk_hz;
	u32 baud_rate;
	int ret;
	unsigned int inst;

	d = kzalloc(sizeof(*d), GFP_KERNEL);
	if (!d)
		return -ENOMEM;

	platform_set_drvdata(pdev, d);

	res = platform_get_resource(pdev, IORESOURCE_MEM, 0);
	d->base = devm_ioremap_resource(&pdev->dev, res);
	if (IS_ERR(d->base)) {
		ret = PTR_ERR(d->base);
		goto err_free;
	}

	irq = platform_get_irq(pdev, 0);
	if (irq < 0) {
		ret = irq;
		goto err_free;
	}
	d->irq = irq;

	/* Parse configuration from Device Tree, with fallbacks */
	uart_clk_hz = default_uart_clk_hz;
	baud_rate = default_baud_rate;
	of_property_read_u32(pdev->dev.of_node, "clock-frequency", &uart_clk_hz);
	of_property_read_u32(pdev->dev.of_node, "baud-rate", &baud_rate);

	d->uart_clk_hz = uart_clk_hz;
	d->baud_rate = baud_rate;

	spin_lock_init(&d->lock);
	init_waitqueue_head(&d->read_wq);
	init_waitqueue_head(&d->write_wq);

	/* Initialize buffer indices */
	d->rx.head = d->rx.tail = 0;
	d->tx.head = d->tx.tail = 0;
	d->rx.overruns = 0;
	d->tx_irq_enabled = false;

	/* Allocate character device numbers */
	ret = alloc_chrdev_region(&d->devt, 0, 1, "uart_irq_char");
	if (ret)
		goto err_free;

	cdev_init(&d->cdev, &uart_irq_fops);
	d->cdev.owner = THIS_MODULE;
	ret = cdev_add(&d->cdev, d->devt, 1);
	if (ret)
		goto err_chrdev;

	/* Create a /dev node */
	mutex_lock(&uart_irq_class_lock);
	if (!uart_irq_class)
		uart_irq_class = class_create(THIS_MODULE, "uart_irq_char");
	mutex_unlock(&uart_irq_class_lock);
	if (IS_ERR(uart_irq_class)) {
		ret = PTR_ERR(uart_irq_class);
		goto err_cdev;
	}

	inst = atomic_fetch_add(1, &uart_irq_instance);
	d->device = device_create(uart_irq_class, &pdev->dev, d->devt, d, "uart_irq%u", inst);
	if (IS_ERR(d->device)) {
		ret = PTR_ERR(d->device);
		goto err_cdev;
	}

	/* Important ordering:
	 * 1) Configure UART while interrupts are disabled
	 * 2) request_irq() to register ISR
	 * 3) enable RX/TX interrupts in hardware
	 */
	pl011_uart_disable(d);
	pl011_disable_all_irqs(d);
	pl011_uart_config(d);

	ret = request_irq(d->irq, uart_irq_handler, 0, "uart_irq_char", d);
	if (ret) {
		dev_err(&pdev->dev, "request_irq(%d) failed: %d\n", d->irq, ret);
		goto err_dev;
	}

	/* Enable UART RX interrupt (TX interrupt stays off until write() queues data). */
	d->tx_irq_enabled = false;
	pl011_enable_rx_irq(d);
	pl011_uart_enable(d);

	dev_info(&pdev->dev,
		 "uart_irq_char: mapped MMIO=%p irq=%d clk=%u baud=%u -> /dev/uart_irq%u\n",
		 d->base, d->irq, d->uart_clk_hz, d->baud_rate, inst);
	return 0;

err_dev:
	device_destroy(uart_irq_class, d->devt);
err_cdev:
	cdev_del(&d->cdev);
err_chrdev:
	unregister_chrdev_region(d->devt, 1);
err_free:
	kfree(d);
	return ret;
}

static int uart_irq_char_remove(struct platform_device *pdev)
{
	struct uart_irq_dev *d = platform_get_drvdata(pdev);

	if (!d)
		return 0;

	/* Disable UART interrupts and UART. */
	pl011_uart_disable(d);
	pl011_disable_all_irqs(d);

	/* Stop ISR and free IRQ line. */
	free_irq(d->irq, d);

	if (d->device)
		device_destroy(uart_irq_class, d->devt);
	cdev_del(&d->cdev);
	unregister_chrdev_region(d->devt, 1);

	kfree(d);
	platform_set_drvdata(pdev, NULL);
	return 0;
}

static const struct of_device_id uart_irq_char_of_match[] = {
	{ .compatible = "raspi,pl011-uart-irq-char" },
	{ /* sentinel */ }
};
MODULE_DEVICE_TABLE(of, uart_irq_char_of_match);

static struct platform_driver uart_irq_char_driver = {
	.probe = uart_irq_char_probe,
	.remove = uart_irq_char_remove,
	.driver = {
		.name = "uart_irq_char",
		.of_match_table = uart_irq_char_of_match,
	},
};

static int __init uart_irq_char_init(void)
{
	int ret;

	mutex_lock(&uart_irq_class_lock);
	uart_irq_class = class_create(THIS_MODULE, "uart_irq_char");
	mutex_unlock(&uart_irq_class_lock);
	if (IS_ERR(uart_irq_class))
		return PTR_ERR(uart_irq_class);

	ret = platform_driver_register(&uart_irq_char_driver);
	if (ret) {
		class_destroy(uart_irq_class);
		uart_irq_class = NULL;
		return ret;
	}

	pr_info("uart_irq_char: module loaded (bind via Device Tree compatible raspi,pl011-uart-irq-char)\n");
	return 0;
}

static void __exit uart_irq_char_exit(void)
{
	platform_driver_unregister(&uart_irq_char_driver);
	mutex_lock(&uart_irq_class_lock);
	if (uart_irq_class)
		class_destroy(uart_irq_class);
	uart_irq_class = NULL;
	mutex_unlock(&uart_irq_class_lock);
	pr_info("uart_irq_char: module unloaded\n");
}

module_init(uart_irq_char_init);
module_exit(uart_irq_char_exit);

MODULE_AUTHOR("Learning example");
MODULE_DESCRIPTION("PL011 UART interrupt-driven char device (RX/TX ring buffers)");
MODULE_LICENSE("GPL");

