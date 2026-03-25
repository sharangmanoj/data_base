#include <stdint.h>

#include "core/systick_stm32f407.h"
#include "drivers/gpio_stm32f407.h"
#include "drivers/uart_stm32f407.h"
#include "tests/test_framework.h"
#include "tests/test_uart_gpio.h"

/*
 * Bare-metal test entry point.
 *
 * UART loopback test requires external wiring:
 *  - Connect UART1_TX (PA9) to UART1_RX (PA10).
 */

#ifndef STM32_SYSTEM_CORE_CLOCK_HZ
#define STM32_SYSTEM_CORE_CLOCK_HZ 84000000U
#endif

#ifndef STM32_USART1_PCLK_HZ
#define STM32_USART1_PCLK_HZ 84000000U
#endif

#ifndef TEST_LED_PORT
#define TEST_LED_PORT GPIO_PORT_A
#endif

#ifndef TEST_LED_PIN
#define TEST_LED_PIN 5U
#endif

static void ensure_led_output(void)
{
    gpio_config_t led_cfg;
    led_cfg.mode = GPIO_MODE_OUTPUT;
    led_cfg.otype = GPIO_OTYPE_PUSHPULL;
    led_cfg.speed = GPIO_SPEED_LOW;
    led_cfg.pull = GPIO_PULL_NONE;
    led_cfg.alternate_function = 0U;

    (void)gpio_configure_pin(TEST_LED_PORT, (uint8_t)TEST_LED_PIN, &led_cfg);
}

static void fail_hook(int32_t error_code)
{
    uint32_t blinks = (error_code < 0) ? (uint32_t)(-error_code) : (uint32_t)error_code;
    blinks = (blinks % 9U) + 1U; /* 1..9 */

    while (1)
    {
        for (uint32_t i = 0U; i < blinks; i++)
        {
            (void)gpio_write_pin(TEST_LED_PORT, (uint8_t)TEST_LED_PIN, 1U);
            systick_delay_ms(150U);
            (void)gpio_write_pin(TEST_LED_PORT, (uint8_t)TEST_LED_PIN, 0U);
            systick_delay_ms(150U);
        }
        systick_delay_ms(600U);
    }
}

static void uart_init_for_tests(void)
{
    uart_config_t cfg;
    cfg.baudrate = 115200U;
    cfg.pclk_hz = STM32_USART1_PCLK_HZ;
    cfg.word_length = UART_WORDLEN_8B;
    cfg.parity = UART_PARITY_NONE;
    cfg.stop_bits = UART_STOPBITS_1;
    cfg.oversampling = UART_OVERSAMPLING_16;
    cfg.enable_tx = 1U;
    cfg.enable_rx = 1U;

    /* USART1: PA9(TX), PA10(RX), AF7 */
    (void)uart_init_pins(UART_INSTANCE_1,
                          &cfg,
                          GPIO_PORT_A, 9U,
                          GPIO_PORT_A, 10U,
                          7U);
}

static void pass_loop_blink(void)
{
    while (1)
    {
        (void)gpio_write_pin(TEST_LED_PORT, (uint8_t)TEST_LED_PIN, 1U);
        systick_delay_ms(250U);
        (void)gpio_write_pin(TEST_LED_PORT, (uint8_t)TEST_LED_PIN, 0U);
        systick_delay_ms(250U);
    }
}

int main(void)
{
    systick_init_ms(STM32_SYSTEM_CORE_CLOCK_HZ);
    ensure_led_output();
    test_set_fail_hook(fail_hook);

    uart_init_for_tests();

    const int test_rc = test_uart_gpio_run(UART_INSTANCE_1, TEST_LED_PORT, (uint8_t)TEST_LED_PIN);
    (void)test_rc;

    pass_loop_blink();
    return 0;
}

