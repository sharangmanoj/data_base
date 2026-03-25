#ifndef GPIO_STM32F407_H
#define GPIO_STM32F407_H

#include <stdint.h>

#include "../core/stm32f407_regs.h"

typedef enum
{
    GPIO_PORT_A = 0,
    GPIO_PORT_B = 1,
    GPIO_PORT_C = 2,
    GPIO_PORT_D = 3,
    GPIO_PORT_E = 4,
    GPIO_PORT_F = 5,
    GPIO_PORT_G = 6,
    GPIO_PORT_H = 7
} gpio_port_t;

typedef enum
{
    GPIO_MODE_INPUT = 0,
    GPIO_MODE_OUTPUT = 1,
    GPIO_MODE_ALTERNATE = 2,
    GPIO_MODE_ANALOG = 3
} gpio_mode_t;

typedef enum
{
    GPIO_OTYPE_PUSHPULL = 0,
    GPIO_OTYPE_OPENDRAIN = 1
} gpio_output_type_t;

typedef enum
{
    GPIO_SPEED_LOW = 0,
    GPIO_SPEED_MEDIUM = 1,
    GPIO_SPEED_HIGH = 2,
    GPIO_SPEED_VERY_HIGH = 3
} gpio_speed_t;

typedef enum
{
    GPIO_PULL_NONE = 0,
    GPIO_PULL_UP = 1,
    GPIO_PULL_DOWN = 2
} gpio_pull_t;

typedef struct
{
    gpio_mode_t mode;
    gpio_output_type_t otype;
    gpio_speed_t speed;
    gpio_pull_t pull;
    uint8_t alternate_function; /* 0..15, only used when mode==ALTERNATE */
} gpio_config_t;

typedef enum
{
    GPIO_STATUS_OK = 0,
    GPIO_STATUS_INVALID_PARAM = -1,
    GPIO_STATUS_CLOCK_FAIL = -2,
} gpio_status_t;

int gpio_configure_pin(gpio_port_t port, uint8_t pin, const gpio_config_t *cfg);
int gpio_write_pin(gpio_port_t port, uint8_t pin, uint8_t value);
int gpio_read_pin(gpio_port_t port, uint8_t pin, uint8_t *out_value);
int gpio_toggle_pin(gpio_port_t port, uint8_t pin);

#endif /* GPIO_STM32F407_H */

