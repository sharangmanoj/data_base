# raspi_uart_irq_char_driver

Interrupt-driven UART character device driver for Raspberry Pi (PL011).

## What you get

- A Linux kernel module that registers a character device.
- `read()` blocks until received UART bytes arrive, then copies bytes out from an **RX circular buffer**.
- `write()` queues bytes into a **TX circular buffer**; **TX interrupts** drain that buffer into the UART FIFO.
- `request_irq()` is used to hook an ISR. The ISR reads UART status, drains RX/TX FIFOs, and wakes user-space.

## Important notes (so it works on a real Pi)

1. **Pick a PL011 UART that is not already used by the kernel console.**
   - If the default kernel driver already owns the same UART MMIO/IRQ, you will get `request_irq()` failures or broken serial output.
   - In the Device Tree, set the original PL011 node to `"status = disabled"` and add a node with `compatible = "raspi,pl011-uart-irq-char"`.
2. **Loopback for testing:** connect UART TX to UART RX for the chosen UART pins.

## Build the kernel module

On the Raspberry Pi (or a system with matching kernel headers):

```bash
cd raspi_uart_irq_char_driver
make
sudo insmod uart_irq_char_driver.ko
```

Check kernel logs:

```bash
dmesg | tail -n 100
```

## Device Tree binding (example)

The module is a `platform_driver` that binds to a Device Tree node with:

`compatible = "raspi,pl011-uart-irq-char"`

That node must provide:

- `reg = <UART_MMIO_BASE UART_SIZE>`
- `interrupts = <...>` (UART IRQ line)
- `clock-frequency = <UARTCLK_HZ>` (optional; fallback is module param)
- `baud-rate = <BAUD>` (optional; fallback is module param)

Example skeleton (addresses/IRQ numbers vary by Pi model):

```dts
/* Disable the default serial node for the same UART, then add: */

uart_irq0: uart@UART_MMIO_BASE {
    compatible = "raspi,pl011-uart-irq-char";
    reg = <UART_MMIO_BASE 0x1000>;
    interrupts = <GIC_SPI UART_IRQ IRQ_TYPE_LEVEL_HIGH>;
    clock-frequency = <48000000>;
    baud-rate = <115200>;
    status = "okay";
};
```

## /dev device file creation steps

This driver uses `device_create()` and should automatically create a node under `/dev/` named `uart_irqN` (N=0,1,2,...) for each bound Device Tree instance.

1. After `insmod`, list device nodes:

```bash
ls -l /dev | grep uart_irq
```

2. If you do not see the node (for example, because `udev` is not running), you can create it manually:

```bash
# Find the major/minor by looking at existing nodes:
ls -l /dev | grep uart_irq

# Example (replace MAJOR MINOR with the real values):
sudo mknod /dev/uart_irq0 c MAJOR MINOR
sudo chmod 666 /dev/uart_irq0
```

In general, the driver log line printed by `dmesg` will show the intended `/dev/<node-name>`.

## Build and run the user program

```bash
cd raspi_uart_irq_char_driver
make -f Makefile.test

# Replace /dev/uart_irq0 with /dev/uart_irq1 etc if needed
./uart_irq_test /dev/uart_irq0 "Hello UART IRQ"
```

## UART interrupt flow (hardware -> ISR -> buffer -> user)

Receive path:

1. UART hardware receives bytes and places them into the RX FIFO.
2. When the UART detects RX FIFO state (RX interrupt condition), it asserts an interrupt line.
3. CPU enters the kernel IRQ subsystem and runs the registered handler (via `request_irq()`).
4. ISR reads UART `MIS` to confirm RX interrupt source, drains RX FIFO by reading `DR` until RX FIFO is empty.
5. ISR pushes received bytes into the RX circular buffer under a `spinlock`.
6. ISR wakes the `read_wq` wait queue.
7. A blocked user-space `read()` wakes up and copies buffered bytes to the application.

Transmit path:

1. User-space calls `write()` with bytes to transmit.
2. Driver copies/enqueues bytes into the TX circular buffer under a `spinlock`.
3. Driver enables `TXIM` in the UART interrupt mask (`IMSC`).
4. When UART TX FIFO can accept more data, hardware triggers TX interrupt.
5. ISR drains TX circular buffer into UART `DR` until TX FIFO is full or TX buffer is empty.
6. When TX buffer becomes empty, driver disables TX interrupts to avoid interrupt storms.

