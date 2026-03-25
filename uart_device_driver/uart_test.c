/*
 * UART Device Driver Test Suite
 * 
 * This program tests the UART character device driver functionality
 * including open, close, read, write, and ioctl operations.
 * 
 * Compile: gcc -Wall -Wextra -g -o uart_test uart_test.c
 * Run: ./uart_test
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <sys/types.h>
#include <errno.h>
#include <assert.h>

/* IOCTL Command Definitions (must match driver) */
#define UART_IOC_MAGIC 'U'
#define UART_GET_BAUD_RATE _IOR(UART_IOC_MAGIC, 1, unsigned int)
#define UART_SET_BAUD_RATE _IOW(UART_IOC_MAGIC, 2, unsigned int)
#define UART_GET_DATA_BITS _IOR(UART_IOC_MAGIC, 3, unsigned int)
#define UART_SET_DATA_BITS _IOW(UART_IOC_MAGIC, 4, unsigned int)

/* Test Configuration */
#define DEVICE_PATH "/dev/uart_dev"
#define TEST_DATA "Hello from UART test!"
#define TEST_BUFFER_SIZE 256

/* Test Status */
typedef enum {
    TEST_PASS = 0,
    TEST_FAIL = 1,
    TEST_SKIP = 2
} test_status_t;

/* Color codes for output */
#define GREEN "\033[32m"
#define RED "\033[31m"
#define YELLOW "\033[33m"
#define RESET "\033[0m"

/* Global test counters */
static int total_tests = 0;
static int passed_tests = 0;
static int failed_tests = 0;
static int skipped_tests = 0;

/*
 * Test Result Logger
 */
static void log_test_result(const char *test_name, test_status_t status, const char *message)
{
    total_tests++;
    
    switch (status) {
    case TEST_PASS:
        printf("%s[PASS]%s %s - %s\n", GREEN, RESET, test_name, message);
        passed_tests++;
        break;
    case TEST_FAIL:
        printf("%s[FAIL]%s %s - %s\n", RED, RESET, test_name, message);
        failed_tests++;
        break;
    case TEST_SKIP:
        printf("%s[SKIP]%s %s - %s\n", YELLOW, RESET, test_name, message);
        skipped_tests++;
        break;
    }
}

/*
 * Test 1: Device File Check
 * Verify the device file exists
 */
static test_status_t test_device_exists(void)
{
    if (access(DEVICE_PATH, F_OK) == 0) {
        log_test_result("Device Exists", TEST_PASS, "Device file found at /dev/uart_dev");
        return TEST_PASS;
    } else {
        log_test_result("Device Exists", TEST_FAIL, 
            "Device file not found. Did you run 'make install'?");
        return TEST_FAIL;
    }
}

/*
 * Test 2: Open Device
 * Test opening the device file
 */
static test_status_t test_open_device(void)
{
    int fd = open(DEVICE_PATH, O_RDWR);
    
    if (fd < 0) {
        log_test_result("Open Device", TEST_FAIL, 
            strerror(errno));
        return TEST_FAIL;
    }
    
    close(fd);
    log_test_result("Open Device", TEST_PASS, "Device opened successfully");
    return TEST_PASS;
}

/*
 * Test 3: Exclusive Access
 * Test that only one process can open the device at a time
 */
static test_status_t test_exclusive_access(void)
{
    int fd1, fd2;
    
    fd1 = open(DEVICE_PATH, O_RDWR);
    if (fd1 < 0) {
        log_test_result("Exclusive Access", TEST_SKIP, "Could not open device");
        return TEST_SKIP;
    }
    
    fd2 = open(DEVICE_PATH, O_RDWR);
    if (fd2 < 0 && errno == EBUSY) {
        log_test_result("Exclusive Access", TEST_PASS, "Device properly locked");
        close(fd1);
        return TEST_PASS;
    }
    
    if (fd2 >= 0) {
        close(fd2);
        close(fd1);
        log_test_result("Exclusive Access", TEST_FAIL, 
            "Device allowed multiple opens (should be exclusive)");
        return TEST_FAIL;
    }
    
    close(fd1);
    log_test_result("Exclusive Access", TEST_FAIL, strerror(errno));
    return TEST_FAIL;
}

/*
 * Test 4: Write Data
 * Test writing data to the device
 */
static test_status_t test_write_data(void)
{
    int fd;
    ssize_t bytes_written;
    const char *test_data = TEST_DATA;
    
    fd = open(DEVICE_PATH, O_RDWR);
    if (fd < 0) {
        log_test_result("Write Data", TEST_SKIP, "Could not open device");
        return TEST_SKIP;
    }
    
    bytes_written = write(fd, test_data, strlen(test_data));
    close(fd);
    
    if (bytes_written == (ssize_t)strlen(test_data)) {
        log_test_result("Write Data", TEST_PASS, 
            "Successfully wrote data");
        return TEST_PASS;
    } else {
        log_test_result("Write Data", TEST_FAIL, 
            "Write returned unexpected byte count");
        return TEST_FAIL;
    }
}

/*
 * Test 5: Write Empty Buffer
 * Test writing zero bytes
 */
static test_status_t test_write_empty(void)
{
    int fd;
    ssize_t bytes_written;
    
    fd = open(DEVICE_PATH, O_RDWR);
    if (fd < 0) {
        log_test_result("Write Empty", TEST_SKIP, "Could not open device");
        return TEST_SKIP;
    }
    
    bytes_written = write(fd, "", 0);
    close(fd);
    
    if (bytes_written == 0) {
        log_test_result("Write Empty", TEST_PASS, 
            "Empty write handled correctly");
        return TEST_PASS;
    } else {
        log_test_result("Write Empty", TEST_FAIL, 
            "Empty write returned unexpected value");
        return TEST_FAIL;
    }
}

/*
 * Test 6: Get Baud Rate
 * Test reading baud rate via IOCTL
 */
static test_status_t test_get_baud_rate(void)
{
    int fd;
    unsigned int baud_rate;
    int ret;
    
    fd = open(DEVICE_PATH, O_RDWR);
    if (fd < 0) {
        log_test_result("Get Baud Rate", TEST_SKIP, "Could not open device");
        return TEST_SKIP;
    }
    
    ret = ioctl(fd, UART_GET_BAUD_RATE, &baud_rate);
    close(fd);
    
    if (ret == 0 && baud_rate == 115200) {
        log_test_result("Get Baud Rate", TEST_PASS, 
            "Baud rate read correctly (115200)");
        return TEST_PASS;
    } else {
        log_test_result("Get Baud Rate", TEST_FAIL, 
            "Failed to get baud rate");
        return TEST_FAIL;
    }
}

/*
 * Test 7: Set Baud Rate
 * Test setting baud rate via IOCTL
 */
static test_status_t test_set_baud_rate(void)
{
    int fd;
    unsigned int baud_rate = 9600;
    unsigned int read_back;
    int ret;
    
    fd = open(DEVICE_PATH, O_RDWR);
    if (fd < 0) {
        log_test_result("Set Baud Rate", TEST_SKIP, "Could not open device");
        return TEST_SKIP;
    }
    
    /* Set baud rate */
    ret = ioctl(fd, UART_SET_BAUD_RATE, &baud_rate);
    if (ret != 0) {
        close(fd);
        log_test_result("Set Baud Rate", TEST_FAIL, 
            "Failed to set baud rate");
        return TEST_FAIL;
    }
    
    /* Read it back */
    ret = ioctl(fd, UART_GET_BAUD_RATE, &read_back);
    close(fd);
    
    if (ret == 0 && read_back == 9600) {
        log_test_result("Set Baud Rate", TEST_PASS, 
            "Baud rate set and read back correctly");
        return TEST_PASS;
    } else {
        log_test_result("Set Baud Rate", TEST_FAIL, 
            "Baud rate mismatch");
        return TEST_FAIL;
    }
}

/*
 * Test 8: Invalid Baud Rate
 * Test setting invalid baud rate
 */
static test_status_t test_invalid_baud_rate(void)
{
    int fd;
    unsigned int baud_rate = 999999;  /* Invalid baud rate */
    int ret;
    
    fd = open(DEVICE_PATH, O_RDWR);
    if (fd < 0) {
        log_test_result("Invalid Baud Rate", TEST_SKIP, "Could not open device");
        return TEST_SKIP;
    }
    
    ret = ioctl(fd, UART_SET_BAUD_RATE, &baud_rate);
    close(fd);
    
    if (ret != 0) {
        log_test_result("Invalid Baud Rate", TEST_PASS, 
            "Invalid baud rate properly rejected");
        return TEST_PASS;
    } else {
        log_test_result("Invalid Baud Rate", TEST_FAIL, 
            "Invalid baud rate accepted");
        return TEST_FAIL;
    }
}

/*
 * Test 9: Get Data Bits
 * Test reading data bits via IOCTL
 */
static test_status_t test_get_data_bits(void)
{
    int fd;
    unsigned int data_bits;
    int ret;
    
    fd = open(DEVICE_PATH, O_RDWR);
    if (fd < 0) {
        log_test_result("Get Data Bits", TEST_SKIP, "Could not open device");
        return TEST_SKIP;
    }
    
    ret = ioctl(fd, UART_GET_DATA_BITS, &data_bits);
    close(fd);
    
    if (ret == 0 && data_bits == 8) {
        log_test_result("Get Data Bits", TEST_PASS, 
            "Data bits read correctly (8)");
        return TEST_PASS;
    } else {
        log_test_result("Get Data Bits", TEST_FAIL, 
            "Failed to get data bits");
        return TEST_FAIL;
    }
}

/*
 * Test 10: Set Data Bits
 * Test setting data bits via IOCTL
 */
static test_status_t test_set_data_bits(void)
{
    int fd;
    unsigned int data_bits = 7;
    unsigned int read_back;
    int ret;
    
    fd = open(DEVICE_PATH, O_RDWR);
    if (fd < 0) {
        log_test_result("Set Data Bits", TEST_SKIP, "Could not open device");
        return TEST_SKIP;
    }
    
    ret = ioctl(fd, UART_SET_DATA_BITS, &data_bits);
    if (ret != 0) {
        close(fd);
        log_test_result("Set Data Bits", TEST_FAIL, 
            "Failed to set data bits");
        return TEST_FAIL;
    }
    
    ret = ioctl(fd, UART_GET_DATA_BITS, &read_back);
    close(fd);
    
    if (ret == 0 && read_back == 7) {
        log_test_result("Set Data Bits", TEST_PASS, 
            "Data bits set and read back correctly");
        return TEST_PASS;
    } else {
        log_test_result("Set Data Bits", TEST_FAIL, 
            "Data bits mismatch");
        return TEST_FAIL;
    }
}

/*
 * Test 11: Invalid Data Bits
 * Test setting invalid data bits
 */
static test_status_t test_invalid_data_bits(void)
{
    int fd;
    unsigned int data_bits = 11;  /* Invalid (must be 5-8) */
    int ret;
    
    fd = open(DEVICE_PATH, O_RDWR);
    if (fd < 0) {
        log_test_result("Invalid Data Bits", TEST_SKIP, "Could not open device");
        return TEST_SKIP;
    }
    
    ret = ioctl(fd, UART_SET_DATA_BITS, &data_bits);
    close(fd);
    
    if (ret != 0) {
        log_test_result("Invalid Data Bits", TEST_PASS, 
            "Invalid data bits properly rejected");
        return TEST_PASS;
    } else {
        log_test_result("Invalid Data Bits", TEST_FAIL, 
            "Invalid data bits accepted");
        return TEST_FAIL;
    }
}

/*
 * Test 12: Multiple Open/Close Cycles
 * Test repeated open and close operations
 */
static test_status_t test_open_close_cycles(void)
{
    int fd;
    int cycle;
    const int num_cycles = 5;
    
    for (cycle = 0; cycle < num_cycles; cycle++) {
        fd = open(DEVICE_PATH, O_RDWR);
        if (fd < 0) {
            log_test_result("Open/Close Cycles", TEST_FAIL, 
                "Failed on cycle %d");
            return TEST_FAIL;
        }
        close(fd);
    }
    
    log_test_result("Open/Close Cycles", TEST_PASS, 
        "Device survived 5 open/close cycles");
    return TEST_PASS;
}

/*
 * Print Test Summary
 */
static void print_summary(void)
{
    printf("\n");
    printf("========================================\n");
    printf("UART Device Driver Test Summary\n");
    printf("========================================\n");
    printf("Total Tests:  %d\n", total_tests);
    printf("%s%-20s: %d%s\n", GREEN, "Passed", passed_tests, RESET);
    printf("%s%-20s: %d%s\n", RED, "Failed", failed_tests, RESET);
    printf("%s%-20s: %d%s\n", YELLOW, "Skipped", skipped_tests, RESET);
    printf("========================================\n");
    
    if (failed_tests == 0) {
        printf("%sAll tests passed!%s\n", GREEN, RESET);
    } else {
        printf("%s%d tests failed%s\n", RED, failed_tests, RESET);
    }
    printf("\n");
}

/*
 * Main Test Runner
 */
int main(int argc, char *argv[])
{
    printf("========================================\n");
    printf("UART Device Driver Unit Tests\n");
    printf("========================================\n\n");

    /* Run all tests */
    test_device_exists();
    test_open_device();
    test_exclusive_access();
    test_write_data();
    test_write_empty();
    test_get_baud_rate();
    test_set_baud_rate();
    test_invalid_baud_rate();
    test_get_data_bits();
    test_set_data_bits();
    test_invalid_data_bits();
    test_open_close_cycles();

    /* Print summary */
    print_summary();

    /* Return exit code based on test results */
    return (failed_tests > 0) ? 1 : 0;
}
