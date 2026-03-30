#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>

#define DEVICE_PATH "/dev/revstr"
#define BUFFER_SIZE 4096

static int tests_run = 0;
static int tests_passed = 0;
static int tests_failed = 0;

static void report_test(const char *id, int condition, const char *desc)
{
    tests_run++;
    if (condition) {
        tests_passed++;
        printf("[PASS] %s: %s\n", id, desc);
    } else {
        tests_failed++;
        printf("[FAIL] %s: %s\n", id, desc);
        if (errno)
            printf("       errno=%d (%s)\n", errno, strerror(errno));
    }
}

static void dump_summary(void)
{
    printf("\nTest summary: %d run, %d passed, %d failed\n",
           tests_run, tests_passed, tests_failed);
}

static ssize_t safe_read(int fd, void *buf, size_t count)
{
    ssize_t ret = read(fd, buf, count);
    if (ret < 0) {
        perror("read");
    }
    return ret;
}

static ssize_t safe_write(int fd, const void *buf, size_t count)
{
    ssize_t ret = write(fd, buf, count);
    if (ret < 0) {
        perror("write");
    }
    return ret;
}

static void test_normal_string(int fd)
{
    const char *input = "hello";
    const char *expected = "olleh";
    char output[BUFFER_SIZE];

    lseek(fd, 0, SEEK_SET);
    ssize_t written = safe_write(fd, input, strlen(input));
    report_test("REVSTR_001", written == (ssize_t)strlen(input), "Write normal string");

    lseek(fd, 0, SEEK_SET);
    ssize_t read_bytes = safe_read(fd, output, sizeof(output));
    int ok = read_bytes == (ssize_t)strlen(expected) &&
             memcmp(output, expected, read_bytes) == 0;
    report_test("REVSTR_002", ok, "Read reversed normal string");
}

static void test_single_character(int fd)
{
    const char *input = "A";
    const char *expected = "A";
    char output[BUFFER_SIZE];

    lseek(fd, 0, SEEK_SET);
    ssize_t written = safe_write(fd, input, strlen(input));
    report_test("REVSTR_003", written == 1, "Write single character");

    lseek(fd, 0, SEEK_SET);
    ssize_t read_bytes = safe_read(fd, output, sizeof(output));
    int ok = read_bytes == 1 && output[0] == expected[0];
    report_test("REVSTR_004", ok, "Read single character unchanged");
}

static void test_empty_string(int fd)
{
    char output[16];

    lseek(fd, 0, SEEK_SET);
    ssize_t written = safe_write(fd, "", 0);
    report_test("REVSTR_005", written == 0, "Write empty string returns 0");

    lseek(fd, 0, SEEK_SET);
    ssize_t read_bytes = safe_read(fd, output, sizeof(output));
    report_test("REVSTR_006", read_bytes == 0, "Read after empty write returns 0");
}

static void test_special_characters(int fd)
{
    const char *input = "abc@123!";
    const char *expected = "!321@cba";
    char output[BUFFER_SIZE];

    lseek(fd, 0, SEEK_SET);
    ssize_t written = safe_write(fd, input, strlen(input));
    report_test("REVSTR_007", written == (ssize_t)strlen(input), "Write special characters");

    lseek(fd, 0, SEEK_SET);
    ssize_t read_bytes = safe_read(fd, output, sizeof(output));
    int ok = read_bytes == (ssize_t)strlen(expected) &&
             memcmp(output, expected, read_bytes) == 0;
    report_test("REVSTR_008", ok, "Read reversed special characters");
}

static void test_long_string(int fd)
{
    char input[BUFFER_SIZE + 100];
    char output[BUFFER_SIZE];

    for (size_t i = 0; i < sizeof(input); ++i)
        input[i] = 'A' + (i % 26);

    lseek(fd, 0, SEEK_SET);
    ssize_t written = safe_write(fd, input, sizeof(input));
    report_test("REVSTR_009", written == BUFFER_SIZE,
                "Write long string truncated to buffer size");

    lseek(fd, 0, SEEK_SET);
    ssize_t read_bytes = safe_read(fd, output, BUFFER_SIZE);
    int ok = read_bytes == BUFFER_SIZE;
    if (ok) {
        for (size_t i = 0; i < (size_t)read_bytes; ++i) {
            if (output[i] != input[BUFFER_SIZE - 1 - i]) {
                ok = 0;
                break;
            }
        }
    }
    report_test("REVSTR_010", ok, "Read reversed truncated long string");
}

static void test_multiple_writes_before_read(int fd)
{
    const char *first = "first";
    const char *second = "second";
    const char *expected = "dnoces";
    char output[BUFFER_SIZE];

    lseek(fd, 0, SEEK_SET);
    safe_write(fd, first, strlen(first));
    safe_write(fd, second, strlen(second));

    lseek(fd, 0, SEEK_SET);
    ssize_t read_bytes = safe_read(fd, output, sizeof(output));
    int ok = read_bytes == (ssize_t)strlen(expected) &&
             memcmp(output, expected, read_bytes) == 0;
    report_test("REVSTR_011", ok, "Multiple writes before read returns latest reversed data");
}

int main(void)
{
    printf("revstr test suite\n");

    int fd = open(DEVICE_PATH, O_RDWR);
    if (fd < 0) {
        perror("open");
        return 1;
    }

    test_normal_string(fd);
    test_single_character(fd);
    test_empty_string(fd);
    test_special_characters(fd);
    test_long_string(fd);
    test_multiple_writes_before_read(fd);

    close(fd);
    dump_summary();

    return tests_failed == 0 ? 0 : 1;
}
