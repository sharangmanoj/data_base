/*
 * uart_irq_test.c
 *
 * User-space test program for the uart_irq_char kernel module.
 *
 * How to test:
 * - Connect UART TX to UART RX (loopback) for the same UART pins.
 * - Build and load the kernel module.
 * - Identify the created device node (e.g. /dev/uart_irq_char*).
 * - Run:
 *     ./uart_irq_test /dev/<node-name> "Hello UART"
 *
 * The driver is byte-oriented:
 * - write() sends raw bytes to the UART
 * - read() returns raw received bytes from the RX circular buffer
 */

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <unistd.h>

static int wait_readable(int fd, int timeout_ms)
{
	fd_set rfds;
	struct timeval tv;
	int ret;

	FD_ZERO(&rfds);
	FD_SET(fd, &rfds);

	tv.tv_sec = timeout_ms / 1000;
	tv.tv_usec = (timeout_ms % 1000) * 1000;

	ret = select(fd + 1, &rfds, NULL, NULL, &tv);
	if (ret < 0)
		return -1;
	if (ret == 0)
		return 0; /* timeout */
	return 1; /* readable */
}

int main(int argc, char **argv)
{
	const char *devnode;
	const char *msg;
	int fd;
	size_t msg_len;

	if (argc < 2) {
		fprintf(stderr, "Usage: %s /dev/<uart_irq_node> [message]\n", argv[0]);
		return 1;
	}

	devnode = argv[1];
	msg = (argc >= 3) ? argv[2] : "Hello from uart_irq_char!\n";
	msg_len = strlen(msg);

	fd = open(devnode, O_RDWR | O_CLOEXEC);
	if (fd < 0) {
		fprintf(stderr, "open(%s) failed: %s\n", devnode, strerror(errno));
		return 1;
	}

	/* Send bytes to UART */
	{
		ssize_t n = write(fd, msg, msg_len);
		if (n < 0) {
			fprintf(stderr, "write failed: %s\n", strerror(errno));
			close(fd);
			return 1;
		}
		fprintf(stdout, "Sent %zd bytes\n", n);
	}

	/* Try to read back (works with loopback wiring).
	 * In real use, you may be reading data sent by another device.
	 */
	{
		char rxbuf[256];
		size_t total = 0;
		const size_t want = msg_len;

		while (total < want) {
			int r = wait_readable(fd, 2000);
			if (r < 0) {
				fprintf(stderr, "select failed: %s\n", strerror(errno));
				break;
			}
			if (r == 0) {
				fprintf(stderr, "Timeout waiting for RX data (read %zu/%zu bytes)\n",
						total, want);
				break;
			}

			ssize_t n = read(fd, rxbuf, sizeof(rxbuf));
			if (n < 0) {
				fprintf(stderr, "read failed: %s\n", strerror(errno));
				break;
			}
			if (n == 0) {
				fprintf(stderr, "read returned 0\n");
				break;
			}

			/* Print what we got */
			if (total + (size_t)n > sizeof(rxbuf))
				n = (ssize_t)(sizeof(rxbuf) - total);

			fprintf(stdout, "RX chunk (%zd bytes): ", n);
			for (ssize_t i = 0; i < n; i++) {
				unsigned char c = (unsigned char)rxbuf[i];
				if (c >= 32 && c <= 126)
					fputc(c, stdout);
				else
					fprintf(stdout, "\\x%02x", c);
			}
			fputc('\n', stdout);

			total += (size_t)n;
		}
	}

	close(fd);
	return 0;
}

