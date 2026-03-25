#include <stdint.h>

#include "core/systick_stm32f407.h"
#include "drivers/uart_stm32f407.h"
#include "drivers/gpio_stm32f407.h"

/*
 * Example app for STM32F407:
 * - UART1 echo (TX=PA9, RX=PA10, AF7)
 * - Toggle LED on PA5
 *
 * Wiring:
 * - Connect PA9 (USART1_TX) <-> your USB-UART adapter RX
 * - Connect PA10 (USART1_RX) <-> your USB-UART adapter TX
 * - LED (or logic analyzer) on PA5 with proper resistor.
 */

/* Set these to match your clock configuration. */
#ifndef STM32_SYSTEM_CORE_CLOCK_HZ
#define STM32_SYSTEM_CORE_CLOCK_HZ 84000000U
#endif

#ifndef STM32_USART1_PCLK_HZ
/* For many configurations PCLK2 equals HCLK when APB2 prescaler is 1. */
#define STM32_USART1_PCLK_HZ 84000000U
#endif

static void app_init_led(void)
{
    gpio_config_t led_cfg;
    led_cfg.mode = GPIO_MODE_OUTPUT;
    led_cfg.otype = GPIO_OTYPE_PUSHPULL;
    led_cfg.speed = GPIO_SPEED_LOW;
    led_cfg.pull = GPIO_PULL_NONE;
    led_cfg.alternate_function = 0U;

    (void)gpio_configure_pin(GPIO_PORT_A, 5U, &led_cfg);
}

static void app_uart_init(void)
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

    (void)uart_init_pins(UART_INSTANCE_1,
                          &cfg,
                          GPIO_PORT_A, 9U,   /* TX  */
                          GPIO_PORT_A, 10U,  /* RX  */
                          7U /* AF7 for USART1 on PA9/PA10 */);
}

int main(void)
{
    systick_init_ms(STM32_SYSTEM_CORE_CLOCK_HZ);
    app_init_led();
    app_uart_init();

    static const uint8_t hello[] = "UART GPIO driver ready\r\n";
    (void)uart_send_buffer(UART_INSTANCE_1, hello, (uint32_t)sizeof(hello) - 1U, 50U);

    while (1)
    {
        uint8_t ch = 0U;
        const int rc = uart_receive_byte(UART_INSTANCE_1, &ch, 1000U);
        if (rc == UART_STATUS_OK)
        {
            /* Echo back received character. */
            (void)uart_send_byte(UART_INSTANCE_1, ch, 50U);

            /* Toggle LED on newline for visibility. */
            if (ch == '\n')
                (void)gpio_toggle_pin(GPIO_PORT_A, 5U);
        }
        else
        {
            /* Optional: keep LED alive on timeout/error. */
            (void)gpio_toggle_pin(GPIO_PORT_A, 5U);
        }
    }
}

