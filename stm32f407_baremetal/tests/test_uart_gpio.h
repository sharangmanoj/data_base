#ifndef TEST_UART_GPIO_H
#define TEST_UART_GPIO_H

#include <stdint.h>

#include "../drivers/uart_stm32f407.h"

int test_uart_gpio_run(uart_instance_t uart, gpio_port_t led_port, uint8_t led_pin);

#endif /* TEST_UART_GPIO_H */

