#include "gpio_stm32f407.h"

static GPIO_TypeDef *gpio_port_base(gpio_port_t port)
{
    switch (port)
    {
        case GPIO_PORT_A: return GPIOA;
        case GPIO_PORT_B: return GPIOB;
        case GPIO_PORT_C: return GPIOC;
        case GPIO_PORT_D: return GPIOD;
        case GPIO_PORT_E: return GPIOE;
        case GPIO_PORT_F: return GPIOF;
        case GPIO_PORT_G: return GPIOG;
        case GPIO_PORT_H: return GPIOH;
        default: return 0;
    }
}

static uint32_t gpio_rcc_ahb1_en_bit(gpio_port_t port)
{
    switch (port)
    {
        case GPIO_PORT_A: return RCC_AHB1ENR_GPIOAEN;
        case GPIO_PORT_B: return RCC_AHB1ENR_GPIOBEN;
        case GPIO_PORT_C: return RCC_AHB1ENR_GPIOCEN;
        case GPIO_PORT_D: return RCC_AHB1ENR_GPIODEN;
        case GPIO_PORT_E: return RCC_AHB1ENR_GPIOEEN;
        case GPIO_PORT_F: return RCC_AHB1ENR_GPIOFEN;
        case GPIO_PORT_G: return RCC_AHB1ENR_GPIOGEN;
        case GPIO_PORT_H: return RCC_AHB1ENR_GPIOHEN;
        default: return 0;
    }
}

int gpio_configure_pin(gpio_port_t port, uint8_t pin, const gpio_config_t *cfg)
{
    if (pin > 15U || cfg == 0)
        return GPIO_STATUS_INVALID_PARAM;

    GPIO_TypeDef *gpio = gpio_port_base(port);
    if (gpio == 0)
        return GPIO_STATUS_INVALID_PARAM;

    /* Enable the GPIO peripheral clock (required before accessing GPIO registers). */
    uint32_t en_bit = gpio_rcc_ahb1_en_bit(port);
    if (en_bit == 0U)
        return GPIO_STATUS_CLOCK_FAIL;
    RCC_AHB1ENR_REG |= en_bit;
    (void)RCC_AHB1ENR_REG; /* Avoid potential unused warnings; ensures write occurred */

    /* Configure MODER (2 bits per pin). */
    const uint32_t moder_shift = (uint32_t)pin * 2U;
    gpio->MODER &= ~(3UL << moder_shift);
    gpio->MODER |= ((uint32_t)cfg->mode & 0x3UL) << moder_shift;

    /* Configure OTYPER (1 bit per pin; only meaningful when mode is output/alternate). */
    const uint32_t otype_shift = (uint32_t)pin;
    gpio->OTYPER &= ~(1UL << otype_shift);
    gpio->OTYPER |= ((uint32_t)cfg->otype & 0x1UL) << otype_shift;

    /* Configure OSPEEDR (2 bits per pin). */
    const uint32_t speed_shift = (uint32_t)pin * 2U;
    gpio->OSPEEDR &= ~(3UL << speed_shift);
    gpio->OSPEEDR |= ((uint32_t)cfg->speed & 0x3UL) << speed_shift;

    /* Configure PUPDR (2 bits per pin). */
    const uint32_t pupd_shift = (uint32_t)pin * 2U;
    gpio->PUPDR &= ~(3UL << pupd_shift);
    gpio->PUPDR |= ((uint32_t)cfg->pull & 0x3UL) << pupd_shift;

    /* Configure alternate function if requested. */
    if (cfg->mode == GPIO_MODE_ALTERNATE)
    {
        if (cfg->alternate_function > 15U)
            return GPIO_STATUS_INVALID_PARAM;

        if (pin < 8U)
        {
            const uint32_t af_shift = (uint32_t)pin * 4U;
            gpio->AFRL &= ~(0xFUL << af_shift);
            gpio->AFRL |= ((uint32_t)cfg->alternate_function & 0xFUL) << af_shift;
        }
        else
        {
            const uint32_t af_shift = ((uint32_t)pin - 8U) * 4U;
            gpio->AFRH &= ~(0xFUL << af_shift);
            gpio->AFRH |= ((uint32_t)cfg->alternate_function & 0xFUL) << af_shift;
        }
    }

    return GPIO_STATUS_OK;
}

int gpio_write_pin(gpio_port_t port, uint8_t pin, uint8_t value)
{
    if (pin > 15U || value > 1U)
        return GPIO_STATUS_INVALID_PARAM;

    GPIO_TypeDef *gpio = gpio_port_base(port);
    if (gpio == 0)
        return GPIO_STATUS_INVALID_PARAM;

    /* Use BSRR to avoid read-modify-write races. */
    const uint32_t mask = 1UL << pin;
    if (value != 0U)
        gpio->BSRR = mask;
    else
        gpio->BSRR = mask << 16U;

    return GPIO_STATUS_OK;
}

int gpio_read_pin(gpio_port_t port, uint8_t pin, uint8_t *out_value)
{
    if (pin > 15U || out_value == 0)
        return GPIO_STATUS_INVALID_PARAM;

    GPIO_TypeDef *gpio = gpio_port_base(port);
    if (gpio == 0)
        return GPIO_STATUS_INVALID_PARAM;

    *out_value = (uint8_t)((gpio->IDR >> pin) & 0x1U);
    return GPIO_STATUS_OK;
}

int gpio_toggle_pin(gpio_port_t port, uint8_t pin)
{
    if (pin > 15U)
        return GPIO_STATUS_INVALID_PARAM;

    GPIO_TypeDef *gpio = gpio_port_base(port);
    if (gpio == 0)
        return GPIO_STATUS_INVALID_PARAM;

    const uint32_t mask = 1UL << pin;
    const uint32_t odr = gpio->ODR;
    if ((odr & mask) != 0U)
        gpio->BSRR = mask << 16U; /* reset */
    else
        gpio->BSRR = mask;        /* set */

    return GPIO_STATUS_OK;
}

