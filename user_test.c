/*
 * USER-SPACE TEST PROGRAM FOR CHARACTER DEVICE DRIVER
 * 
 * Comprehensive test suite for char_driver
 * Tests all driver functionality with error handling
 * 
 * Build: gcc -o user_test user_test.c
 * Run:   ./user_test
 * 
 * Exit codes:
 * 0 - All tests passed
 * 1 - One or more tests failed
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/poll.h>
#include <sys/select.h>
#include <errno.h>
#include <time.h>

/* =========================================================================
 * IOCTL COMMAND DEFINITIONS - MUST MATCH DRIVER
 * ========================================================================= */

#define CHAR_DRIVER_MAGIC 0xCD

#define IOCTL_CLEAR_BUFFER      _IO(CHAR_DRIVER_MAGIC, 1)
#define IOCTL_GET_BUFFER_SIZE   _IOR(CHAR_DRIVER_MAGIC, 2, size_t)
#define IOCTL_GET_BUFFER_CONTENT _IOR(CHAR_DRIVER_MAGIC, 3, char*)

/* =========================================================================
 * CONFIGURATION
 * ========================================================================= */

#define DEVICE_PATH "/dev/char_driver"
#define BUFFER_SIZE 4096
#define TEST_DATA_SIZE 128

/* Color codes for output */
#define GREEN   "\x1b[32m"
#define RED     "\x1b[31m"
#define YELLOW  "\x1b[33m"
#define RESET   "\x1b[0m"

/* =========================================================================
 * TEST FRAMEWORK
 * ========================================================================= */

static int test_count = 0;
static int test_pass = 0;
static int test_fail = 0;

/*
 * Assert macro for test framework
 * Prints result, updates counters
 */
#define TEST_ASSERT(test_id, condition, msg) \
	do { \
		test_count++; \
		if (condition) { \
			test_pass++; \
			printf(GREEN "✓ PASS" RESET " [%s] %s\n", test_id, msg); \
		} else { \
			test_fail++; \
			printf(RED "✗ FAIL" RESET " [%s] %s\n", test_id, msg); \
			if (errno) \
				printf("  Error: %s (errno=%d)\n", strerror(errno), errno); \
		} \
	} while (0)

#define TEST_SECTION(name) \
	printf("\n" YELLOW "=== %s ===" RESET "\n", name)

/* =========================================================================
 * TEST SUITE FUNCTIONS
 * ========================================================================= */

/*
 * TEST 1: Device file exists and accessible
 */
void test_device_exists(void)
{
	TEST_SECTION("Device Existence");
	
	if (access(DEVICE_PATH, F_OK) == 0) {
		TEST_ASSERT("DEV_001", 1, "Device file exists");
	} else {
		TEST_ASSERT("DEV_001", 0, "Device file exists");
		printf("  Hint: Load kernel module: sudo insmod char_driver.ko\n");
		return;
	}

	if (access(DEVICE_PATH, R_OK) == 0) {
		TEST_ASSERT("DEV_002", 1, "Device file is readable");
	} else {
		TEST_ASSERT("DEV_002", 0, "Device file is readable");
	}

	if (access(DEVICE_PATH, W_OK) == 0) {
		TEST_ASSERT("DEV_003", 1, "Device file is writable");
	} else {
		TEST_ASSERT("DEV_003", 0, "Device file is writable");
	}
}

/*
 * TEST 2: Device open/close
 */
void test_device_open_close(void)
{
	TEST_SECTION("Open/Close Operations");
	
	int fd = open(DEVICE_PATH, O_RDWR);
	TEST_ASSERT("OPEN_001", fd >= 0, "Open device file");
	
	if (fd < 0)
		return;
	
	int ret = close(fd);
	TEST_ASSERT("CLOSE_001", ret == 0, "Close device file");
}

/*
 * TEST 3: Multiple opens
 */
void test_multiple_opens(void)
{
	TEST_SECTION("Multiple Open Handles");
	
	int fd1 = open(DEVICE_PATH, O_RDWR);
	TEST_ASSERT("MULTI_001", fd1 >= 0, "First open");
	
	if (fd1 < 0)
		return;
	
	int fd2 = open(DEVICE_PATH, O_RDWR);
	TEST_ASSERT("MULTI_002", fd2 >= 0, "Second open");
	
	int fd3 = open(DEVICE_PATH, O_RDWR);
	TEST_ASSERT("MULTI_003", fd3 >= 0, "Third open");
	
	close(fd1);
	close(fd2);
	close(fd3);
}

/*
 * TEST 4: Write operations
 */
void test_write_operations(void)
{
	TEST_SECTION("Write Operations");
	
	int fd = open(DEVICE_PATH, O_RDWR);
	if (fd < 0) {
		TEST_ASSERT("WRITE_001", 0, "Cannot test write - device open failed");
		return;
	}

	/* Test 1: Simple write */
	const char *test_data = "Hello, Kernel Driver!";
	ssize_t ret = write(fd, test_data, strlen(test_data));
	TEST_ASSERT("WRITE_001", ret == (ssize_t)strlen(test_data),
		    "Write returns correct byte count");

	/* Test 2: Write different data */
	const char *test_data2 = "Second write test";
	ret = write(fd, test_data2, strlen(test_data2));
	TEST_ASSERT("WRITE_002", ret == (ssize_t)strlen(test_data2),
		    "Write replaces previous buffer");

	/* Test 3: Write empty data */
	ret = write(fd, "", 0);
	TEST_ASSERT("WRITE_003", ret == 0, "Write zero bytes returns 0");

	/* Test 4: Write large data (near buffer limit) */
	char large_buf[BUFFER_SIZE - 100];
	memset(large_buf, 'A', sizeof(large_buf));
	ret = write(fd, large_buf, sizeof(large_buf));
	TEST_ASSERT("WRITE_004", ret == (ssize_t)sizeof(large_buf),
		    "Write near buffer limit");

	/* Test 5: Write exceeding buffer size */
	char huge_buf[BUFFER_SIZE * 2];
	errno = 0;
	ret = write(fd, huge_buf, sizeof(huge_buf));
	TEST_ASSERT("WRITE_005", ret < 0 && errno == EINVAL,
		    "Write exceeding buffer rejected with EINVAL");

	close(fd);
}

/*
 * TEST 5: Read operations
 */
void test_read_operations(void)
{
	TEST_SECTION("Read Operations");
	
	int fd = open(DEVICE_PATH, O_RDWR);
	if (fd < 0) {
		TEST_ASSERT("READ_001", 0, "Cannot test read - device open failed");
		return;
	}

	/* Setup: write test data */
	const char *test_data = "Test data for reading";
	write(fd, test_data, strlen(test_data));

	/* Test 1: Read all data */
	char read_buf[BUFFER_SIZE];
	ssize_t ret = read(fd, read_buf, BUFFER_SIZE);
	int match = (ret == (ssize_t)strlen(test_data) && 
	             memcmp(read_buf, test_data, ret) == 0);
	TEST_ASSERT("READ_001", match, "Read returns written data");

	/* Reset file position */
	lseek(fd, 0, SEEK_SET);

	/* Test 2: Partial read */
	memset(read_buf, 0, sizeof(read_buf));
	ret = read(fd, read_buf, 4);
	TEST_ASSERT("READ_002", ret == 4, "Partial read (4 bytes)");

	/* Test 3: Read remaining data */
	memset(read_buf, 0, sizeof(read_buf));
	ret = read(fd, read_buf, BUFFER_SIZE);
	TEST_ASSERT("READ_003", ret == (ssize_t)(strlen(test_data) - 4),
		    "Read remaining data after partial read");

	/* Test 4: Read at EOF */
	ret = read(fd, read_buf, BUFFER_SIZE);
	TEST_ASSERT("READ_004", ret == 0, "Read at EOF returns 0");

	/* Test 5: Read empty buffer */
	lseek(fd, 0, SEEK_SET);
	ioctl(fd, IOCTL_CLEAR_BUFFER);
	memset(read_buf, 0, sizeof(read_buf));
	ret = read(fd, read_buf, BUFFER_SIZE);
	TEST_ASSERT("READ_005", ret == 0, "Read from empty buffer returns 0");

	close(fd);
}

/*
 * TEST 6: LLSEEK operations
 */
void test_llseek_operations(void)
{
	TEST_SECTION("LLSEEK (Seek) Operations");
	
	int fd = open(DEVICE_PATH, O_RDWR);
	if (fd < 0) {
		TEST_ASSERT("SEEK_001", 0, "Cannot test seek - open failed");
		return;
	}

	/* Setup: write test data */
	const char *test_data = "0123456789";
	write(fd, test_data, strlen(test_data));

	/* Test 1: SEEK_SET */
	off_t pos = lseek(fd, 0, SEEK_SET);
	TEST_ASSERT("SEEK_001", pos == 0, "SEEK_SET to beginning");

	/* Test 2: SEEK_CUR forward */
	pos = lseek(fd, 5, SEEK_CUR);
	TEST_ASSERT("SEEK_002", pos == 5, "SEEK_CUR forward by 5");

	/* Test 3: SEEK_END */
	pos = lseek(fd, 0, SEEK_END);
	TEST_ASSERT("SEEK_003", pos == (off_t)strlen(test_data),
		    "SEEK_END to end of buffer");

	/* Test 4: Negative SEEK_CUR */
	pos = lseek(fd, -3, SEEK_CUR);
	TEST_ASSERT("SEEK_004", pos == (off_t)(strlen(test_data) - 3),
		    "SEEK_CUR backward by 3");

	/* Test 5: SEEK_SET to middle */
	pos = lseek(fd, 5, SEEK_SET);
	char buf[2];
	read(fd, buf, 1);
	TEST_ASSERT("SEEK_005", buf[0] == '5', "Read from seeked position");

	close(fd);
}

/*
 * TEST 7: IOCTL operations
 */
void test_ioctl_operations(void)
{
	TEST_SECTION("IOCTL Operations");
	
	int fd = open(DEVICE_PATH, O_RDWR);
	if (fd < 0) {
		TEST_ASSERT("IOCTL_001", 0, "Cannot test ioctl - open failed");
		return;
	}

	/* Setup: write test data */
	const char *test_data = "IOCTL test data";
	write(fd, test_data, strlen(test_data));

	/* Test 1: GET_BUFFER_SIZE */
	size_t size = 0;
	int ret = ioctl(fd, IOCTL_GET_BUFFER_SIZE, &size);
	TEST_ASSERT("IOCTL_001", ret == 0 && size == strlen(test_data),
		    "GET_BUFFER_SIZE returns correct size");

	/* Test 2: CLEAR_BUFFER */
	ret = ioctl(fd, IOCTL_CLEAR_BUFFER);
	TEST_ASSERT("IOCTL_002", ret == 0, "CLEAR_BUFFER succeeds");

	/* Test 3: Buffer is actually cleared */
	size = 0;
	ioctl(fd, IOCTL_GET_BUFFER_SIZE, &size);
	TEST_ASSERT("IOCTL_003", size == 0, "Buffer size is 0 after clear");

	/* Test 4: GET_BUFFER_CONTENT after write */
	write(fd, "ABC", 3);
	char content_buf[100];
	memset(content_buf, 0, sizeof(content_buf));
	ret = ioctl(fd, IOCTL_GET_BUFFER_CONTENT, content_buf);
	int match = (ret == 3 && memcmp(content_buf, "ABC", 3) == 0);
	TEST_ASSERT("IOCTL_004", match, "GET_BUFFER_CONTENT returns data");

	/* Test 5: Invalid ioctl command */
	errno = 0;
	ret = ioctl(fd, 0xDEADBEEF, NULL);
	TEST_ASSERT("IOCTL_005", ret < 0 && errno == ENOTTY,
		    "Invalid ioctl returns ENOTTY");

	close(fd);
}

/*
 * TEST 8: POLL operations
 */
void test_poll_operations(void)
{
	TEST_SECTION("POLL Operations");
	
	int fd = open(DEVICE_PATH, O_RDWR);
	if (fd < 0) {
		TEST_ASSERT("POLL_001", 0, "Cannot test poll - open failed");
		return;
	}

	/* Test 1: Poll on empty buffer (should be writable, not readable) */
	struct pollfd pfd = { .fd = fd, .events = POLLIN | POLLOUT };
	int ret = poll(&pfd, 1, 0);
	TEST_ASSERT("POLL_001", ret == 1, "Poll returns 1 (device ready)");

	/* Empty buffer should be writable but not readable */
	int readable = (pfd.revents & (POLLIN | POLLRDNORM)) != 0;
	int writable = (pfd.revents & (POLLOUT | POLLWRNORM)) != 0;
	TEST_ASSERT("POLL_002", !readable && writable,
		    "Empty buffer: not readable, writable");

	/* Test 2: Poll after write (should be readable) */
	write(fd, "Data", 4);
	pfd.revents = 0;
	ret = poll(&pfd, 1, 0);
	readable = (pfd.revents & (POLLIN | POLLRDNORM)) != 0;
	writable = (pfd.revents & (POLLOUT | POLLWRNORM)) != 0;
	TEST_ASSERT("POLL_003", readable && writable,
		    "With data: readable and writable");

	/* Test 3: Poll after buffer clear */
	ioctl(fd, IOCTL_CLEAR_BUFFER);
	pfd.revents = 0;
	ret = poll(&pfd, 1, 0);
	readable = (pfd.revents & (POLLIN | POLLRDNORM)) != 0;
	TEST_ASSERT("POLL_004", !readable,
		    "After clear: not readable again");

	close(fd);
}

/*
 * TEST 9: Concurrent access
 */
void test_concurrent_access(void)
{
	TEST_SECTION("Concurrent Access");
	
	/* Open multiple file descriptors */
	int fd1 = open(DEVICE_PATH, O_RDWR);
	int fd2 = open(DEVICE_PATH, O_RDWR);
	
	if (fd1 < 0 || fd2 < 0) {
		TEST_ASSERT("CONC_001", 0, "Cannot test concurrent - open failed");
		return;
	}

	/* Test 1: Write on one fd, read on another */
	write(fd1, "Concurrent test", 15);
	char buf[100];
	ssize_t ret = read(fd2, buf, sizeof(buf));
	TEST_ASSERT("CONC_001", ret == 15 && memcmp(buf, "Concurrent test", 15) == 0,
		    "Write on fd1, read on fd2");

	/* Test 2: Multiple interleaved operations */
	write(fd1, "FD1", 3);
	lseek(fd2, 0, SEEK_SET);
	read(fd2, buf, 3);
	TEST_ASSERT("CONC_002", memcmp(buf, "FD1", 3) == 0,
		    "Read reflects latest write");

	close(fd1);
	close(fd2);
}

/*
 * TEST 10: Stress test
 */
void test_stress(void)
{
	TEST_SECTION("Stress Test");
	
	int fd = open(DEVICE_PATH, O_RDWR);
	if (fd < 0) {
		TEST_ASSERT("STRESS_001", 0, "Cannot test stress - open failed");
		return;
	}

	/* Test 1: Repeated write/read/clear cycles */
	int iterations = 1000;
	int successes = 0;

	for (int i = 0; i < iterations; i++) {
		char write_buf[64];
		snprintf(write_buf, sizeof(write_buf), "Stress test iteration %d", i);
		
		int ret = write(fd, write_buf, strlen(write_buf));
		if (ret > 0) {
			char read_buf[256];
			ret = read(fd, read_buf, sizeof(read_buf));
			if (ret > 0 && memcmp(read_buf, write_buf, ret) == 0) {
				successes++;
			}
		}
		
		lseek(fd, 0, SEEK_SET);
	}

	TEST_ASSERT("STRESS_001", successes == iterations,
		    "1000 iterations of write/read all successful");

	close(fd);
}

/*
 * TEST 11: Edge cases
 */
void test_edge_cases(void)
{
	TEST_SECTION("Edge Cases");
	
	int fd = open(DEVICE_PATH, O_RDWR);
	if (fd < 0) {
		TEST_ASSERT("EDGE_001", 0, "Cannot test edge cases - open failed");
		return;
	}

	/* Test 1: Read with NULL buffer (should fail gracefully) */
	errno = 0;
	ssize_t ret = read(fd, NULL, 100);
	
	/* Expected: either -EFAULT or segfault caught by kernel */
	TEST_ASSERT("EDGE_001", ret < 0 || ret == 0,
		    "Read with NULL buffer handled");

	/* Test 2: Write with NULL buffer (same) */
	errno = 0;
	ret = write(fd, NULL, 100);
	TEST_ASSERT("EDGE_002", ret < 0 || ret == 0,
		    "Write with NULL buffer handled");

	/* Test 3: Zero-length write */
	errno = 0;
	ret = write(fd, "data", 0);
	TEST_ASSERT("EDGE_003", ret == 0,
		    "Zero-length write returns 0");

	/* Test 4: Seek to invalid position (before buffer) */
	write(fd, "Test", 4);
	errno = 0;
	off_t pos = lseek(fd, -100, SEEK_SET);
	TEST_ASSERT("EDGE_004", pos < 0 && errno == EINVAL,
		    "Seek to negative position rejected");

	close(fd);
}

/*
 * TEST 12: Report generation
 */
void test_report(void)
{
	TEST_SECTION("Test Report");
	printf("\nTotal Tests: %d\n", test_count);
	printf(GREEN "Passed: %d\n" RESET, test_pass);
	if (test_fail > 0)
		printf(RED "Failed: %d\n" RESET, test_fail);
	else
		printf("Failed: 0\n");
	
	printf("\nResult: ");
	if (test_fail == 0) {
		printf(GREEN "ALL TESTS PASSED ✓\n" RESET);
	} else {
		printf(RED "SOME TESTS FAILED ✗\n" RESET);
	}
}

/* =========================================================================
 * MAIN PROGRAM
 * ========================================================================= */

int main(int argc, char *argv[])
{
	printf("\n");
	printf("╔════════════════════════════════════════════════════════════╗\n");
	printf("║   CHARACTER DEVICE DRIVER - USER-SPACE TEST SUITE          ║\n");
	printf("║   Linux Kernel 6.8+                                        ║\n");
	printf("╚════════════════════════════════════════════════════════════╝\n");

	errno = 0;

	/* Execute all tests in sequence */
	test_device_exists();
	test_device_open_close();
	test_multiple_opens();
	test_write_operations();
	test_read_operations();
	test_llseek_operations();
	test_ioctl_operations();
	test_poll_operations();
	test_concurrent_access();
	test_stress();
	test_edge_cases();

	/* Print detailed report */
	test_report();

	printf("\n");
	printf("═══════════════════════════════════════════════════════════════\n");
	printf("Test execution: %s\n", test_fail == 0 ? "SUCCESS" : "FAILURE");
	printf("═══════════════════════════════════════════════════════════════\n");
	printf("\nNext steps:\n");
	printf("  - Review driver logs: sudo dmesg | tail -50\n");
	printf("  - Check device permissions: ls -la /dev/char_driver\n");
	printf("  - Unload driver: sudo rmmod char_driver\n");
	printf("\n");

	return test_fail == 0 ? 0 : 1;
}

/* =========================================================================
 * END OF TEST PROGRAM
 * ========================================================================= */
