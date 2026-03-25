#include "test_uart_gpio.h"

#include "../drivers/uart_stm32f407.h"
#include "../drivers/gpio_stm32f407.h"
#include "../core/systick_stm32f407.h"
#include "test_framework.h"

#define UART_TEST_TIMEOUT_MS_PER_BYTE (100U)

int test_uart_gpio_run(uart_instance_t uart,
                         gpio_port_t led_port,
                         uint8_t led_pin)
{
    /* GPIO output test: set -> read -> set -> read. */
    gpio_config_t led_cfg;
    led_cfg.mode = GPIO_MODE_OUTPUT;
    led_cfg.otype = GPIO_OTYPE_PUSHPULL;
    led_cfg.speed = GPIO_SPEED_LOW;
    led_cfg.pull = GPIO_PULL_NONE;
    led_cfg.alternate_function = 0U;

    int rc = gpio_configure_pin(led_port, led_pin, &led_cfg);
    TEST_ASSERT_TRUE(rc == GPIO_STATUS_OK, -10);

    for (uint32_t i = 0U; i < 4U; i++)
    {
        (void)systick_wait_until(systick_get_ms(), 0U);
        rc = gpio_write_pin(led_port, led_pin, 1U);
        TEST_ASSERT_TRUE(rc == GPIO_STATUS_OK, -11);
        systick_delay_ms(5U);
        uint8_t v = 0U;
        rc = gpio_read_pin(led_port, led_pin, &v);
        TEST_ASSERT_TRUE(rc == GPIO_STATUS_OK, -12);
        TEST_ASSERT_TRUE(v == 1U, -13);

        rc = gpio_write_pin(led_port, led_pin, 0U);
        TEST_ASSERT_TRUE(rc == GPIO_STATUS_OK, -14);
        systick_delay_ms(5U);
        rc = gpio_read_pin(led_port, led_pin, &v);
        TEST_ASSERT_TRUE(rc == GPIO_STATUS_OK, -15);
        TEST_ASSERT_TRUE(v == 0U, -16);
    }

    /* UART loopback test.
     * Requires external loopback: connect UART TX to UART RX.
     */
    static const uint8_t pattern[] = {
        'U','A','R','T','-','L','O','O','P','B','A','C','K','!','\r','\n'
    };
    const uint32_t len = (uint32_t)sizeof(pattern);

    rc = uart_flush_rx(uart);
    TEST_ASSERT_TRUE(rc == UART_STATUS_OK, -20);

    rc = uart_send_buffer(uart, pattern, len, 50U);
    TEST_ASSERT_TRUE(rc == UART_STATUS_OK, -21);

    uint8_t rx_buf[sizeof(pattern)];
    rc = uart_receive_buffer(uart, rx_buf, len, UART_TEST_TIMEOUT_MS_PER_BYTE);
    TEST_ASSERT_TRUE(rc == UART_STATUS_OK, -22);

    for (uint32_t i = 0U; i < len; i++)
    {
        TEST_ASSERT_TRUE(rx_buf[i] == pattern[i], -30 - (int32_t)i);
    }

    return TEST_OK;
}

