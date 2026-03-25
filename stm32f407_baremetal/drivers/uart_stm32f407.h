#ifndef UART_STM32F407_H
#define UART_STM32F407_H

#include <stdint.h>

#include "gpio_stm32f407.h"
#include "../core/stm32f407_regs.h"

typedef enum
{
    UART_INSTANCE_1 = 0,
    UART_INSTANCE_2 = 1,
    UART_INSTANCE_3 = 2
} uart_instance_t;

typedef enum
{
    UART_WORDLEN_8B = 0,
    UART_WORDLEN_9B = 1
} uart_word_length_t;

typedef enum
{
    UART_PARITY_NONE = 0,
    UART_PARITY_EVEN = 2,
    UART_PARITY_ODD = 3
} uart_parity_t;

typedef enum
{
    UART_STOPBITS_1 = 0,
    UART_STOPBITS_2 = 2
} uart_stop_bits_t;

typedef enum
{
    UART_OVERSAMPLING_16 = 16,
    UART_OVERSAMPLING_8 = 8
} uart_oversampling_t;

typedef struct
{
    uint32_t baudrate;
    uint32_t pclk_hz; /* Peripheral clock feeding the UART */
    uart_word_length_t word_length;
    uart_parity_t parity;
    uart_stop_bits_t stop_bits;
    uart_oversampling_t oversampling;
    uint8_t enable_tx;
    uint8_t enable_rx;
} uart_config_t;

typedef enum
{
    UART_STATUS_OK = 0,
    UART_STATUS_INVALID_PARAM = -1,
    UART_STATUS_CLOCK_FAIL = -2,
    UART_STATUS_TIMEOUT = -3,
    UART_STATUS_UART_ERROR = -4
} uart_status_t;

typedef struct
{
    uint8_t tx_gpio_af; /* Alternate function number for TX pin */
} uart_pin_config_t;

int uart_init_pins(uart_instance_t inst,
                    const uart_config_t *cfg,
                    gpio_port_t tx_port,
                    uint8_t tx_pin,
                    gpio_port_t rx_port,
                    uint8_t rx_pin,
                    uint8_t uart_af);

int uart_send_byte(uart_instance_t inst, uint8_t byte, uint32_t timeout_ms);
int uart_receive_byte(uart_instance_t inst, uint8_t *out_byte, uint32_t timeout_ms);
int uart_send_buffer(uart_instance_t inst, const uint8_t *buf, uint32_t len, uint32_t timeout_ms_per_byte);
int uart_receive_buffer(uart_instance_t inst, uint8_t *buf, uint32_t len, uint32_t timeout_ms_per_byte);

int uart_flush_rx(uart_instance_t inst);

#endif /* UART_STM32F407_H */

