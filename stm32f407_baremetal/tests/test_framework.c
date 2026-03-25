#include "test_framework.h"

static test_fail_hook_t g_fail_hook = 0;

void test_set_fail_hook(test_fail_hook_t hook)
{
    g_fail_hook = hook;
}

void test_fail(int32_t error_code)
{
    if (g_fail_hook != 0)
    {
        g_fail_hook(error_code);
    }

    /* No hook installed: fail safe by spinning. */
    while (1)
    {
    }
}

