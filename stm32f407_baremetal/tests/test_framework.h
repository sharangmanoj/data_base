#ifndef TEST_FRAMEWORK_H
#define TEST_FRAMEWORK_H

#include <stdint.h>

/* Simple test helpers for bare-metal runs. */
typedef enum
{
    TEST_OK = 0,
    TEST_FAIL = -1
} test_status_t;

typedef void (*test_fail_hook_t)(int32_t error_code);

void test_set_fail_hook(test_fail_hook_t hook);
void test_fail(int32_t error_code);

#define TEST_ASSERT_TRUE(cond, err_code) \
    do { if (!(cond)) { test_fail((err_code)); } } while (0)

#endif /* TEST_FRAMEWORK_H */

