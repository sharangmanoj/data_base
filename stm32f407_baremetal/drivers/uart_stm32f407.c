#include "uart_stm32f407.h"

#include "../core/systick_stm32f407.h"

static USART_TypeDef *uart_regs(uart_instance_t inst)
{
    switch (inst)
    {
        case UART_INSTANCE_1: return USART1;
        case UART_INSTANCE_2: return USART2;
        case UART_INSTANCE_3: return USART3;
        default: return 0;
    }
}

static uint32_t uart_rcc_enable_bit(uart_instance_t inst)
{
    switch (inst)
    {
        case UART_INSTANCE_1: return RCC_APB2ENR_USART1EN;
        case UART_INSTANCE_2: return RCC_APB1ENR_USART2EN;
        case UART_INSTANCE_3: return RCC_APB1ENR_USART3EN;
        default: return 0U;
    }
}

static void uart_rcc_enable(uart_instance_t inst)
{
    const uint32_t en_bit = uart_rcc_enable_bit(inst);
    if (en_bit == 0U)
        return;

    /* USART1 is on APB2; USART2/3 are on APB1. */
    if (inst == UART_INSTANCE_1)
        RCC_APB2ENR_REG |= en_bit;
    else
        RCC_APB1ENR_REG |= en_bit;
}

static uint32_t usart_brr_compute(uint32_t pclk_hz, uint32_t baudrate, uart_oversampling_t oversampling)
{
    if (pclk_hz == 0U || baudrate == 0U)
        return 0U;

    /* Use 64-bit arithmetic to avoid overflow during fixed-point rounding. */
    if (oversampling == UART_OVERSAMPLING_8)
    {
        const uint64_t denom = (uint64_t)baudrate * 8ULL;
        const uint64_t usartdiv_x1 = ((uint64_t)pclk_hz << 4) / denom; /* scale to keep mantissa */
        (void)usartdiv_x1;

        const uint64_t mantissa = (uint64_t)pclk_hz / denom;
        const uint64_t remainder = (uint64_t)pclk_hz - (mantissa * denom);

        /* fraction is (remainder * 8) / denom, rounded to nearest. */
        const uint64_t fraction = (remainder * 8ULL + denom / 2ULL) / denom;

        return (uint32_t)((mantissa << 4U) | (fraction & 0xFUL));
    }
    else
    {
        /* Default oversampling 16 */
        const uint64_t denom = (uint64_t)baudrate * 16ULL;
        const uint64_t mantissa = (uint64_t)pclk_hz / denom;
        const uint64_t remainder = (uint64_t)pclk_hz - (mantissa * denom);

        /* fraction is (remainder * 16) / denom, rounded to nearest. */
        const uint64_t fraction = (remainder * 16ULL + denom / 2ULL) / denom;

        return (uint32_t)((mantissa << 4U) | (fraction & 0xFUL));
    }
}

static int uart_wait_flag_set(USART_TypeDef *u, volatile uint32_t *sr_reg, uint32_t flag_mask, uint32_t timeout_ms)
{
    (void)sr_reg;
    const uint32_t start_ms = systick_get_ms();
    while ( ((u->SR & flag_mask) == 0U) )
    {
        if (timeout_ms != 0U && (systick_get_ms() - start_ms) >= timeout_ms)
            return UART_STATUS_TIMEOUT;
    }
    return UART_STATUS_OK;
}

static void uart_clear_errors(USART_TypeDef *u)
{
    /* Clear ORE by reading SR then DR (or by reading DR while SR has ORE set).
     * For simplicity, read SR and then DR once; this clears the relevant error flags.
     */
    volatile uint32_t sr = u->SR;
    (void)sr;
    volatile uint32_t dr = u->DR;
    (void)dr;
}

int uart_init_pins(uart_instance_t inst,
                    const uart_config_t *cfg,
                    gpio_port_t tx_port,
                    uint8_t tx_pin,
                    gpio_port_t rx_port,
                    uint8_t rx_pin,
                    uint8_t uart_af)
{
    if (cfg == 0 || cfg->baudrate == 0U || cfg->pclk_hz == 0U)
        return UART_STATUS_INVALID_PARAM;
    if (tx_pin > 15U || rx_pin > 15U)
        return UART_STATUS_INVALID_PARAM;
    if (uart_af > 15U)
        return UART_STATUS_INVALID_PARAM;

    USART_TypeDef *u = uart_regs(inst);
    if (u == 0)
        return UART_STATUS_INVALID_PARAM;

    /* Enable peripheral clocks for USART first. */
    uart_rcc_enable(inst);

    /* Configure GPIO pins for alternate function (USART TX/RX). */
    gpio_config_t gpio_cfg;
    gpio_cfg.mode = GPIO_MODE_ALTERNATE;
    gpio_cfg.otype = GPIO_OTYPE_PUSHPULL;
    gpio_cfg.speed = GPIO_SPEED_VERY_HIGH;
    gpio_cfg.pull = GPIO_PULL_NONE;
    gpio_cfg.alternate_function = uart_af;

    int rc = gpio_configure_pin(tx_port, tx_pin, &gpio_cfg);
    if (rc != GPIO_STATUS_OK)
        return UART_STATUS_CLOCK_FAIL;

    rc = gpio_configure_pin(rx_port, rx_pin, &gpio_cfg);
    if (rc != GPIO_STATUS_OK)
        return UART_STATUS_CLOCK_FAIL;

    /* Disable USART before reconfiguration. */
    u->CR1 &= ~USART_CR1_UE;

    /* Build baud rate register. */
    const uint32_t brr = usart_brr_compute(cfg->pclk_hz, cfg->baudrate, cfg->oversampling);
    if (brr == 0U)
        return UART_STATUS_INVALID_PARAM;

    /* Configure CR1: word length, parity, oversampling, TE/RE. */
    uint32_t cr1 = 0U;
    if (cfg->oversampling == UART_OVERSAMPLING_8)
        cr1 |= USART_CR1_OVER8;

    if (cfg->word_length == UART_WORDLEN_9B)
        cr1 |= USART_CR1_M;

    /* Parity: NONE/EVENT/ODD */
    if (cfg->parity != UART_PARITY_NONE)
    {
        cr1 |= USART_CR1_PCE;
        if (cfg->parity == UART_PARITY_ODD)
            cr1 |= USART_CR1_PS;
        else
            cr1 |= 0U; /* even parity => PS=0 */
    }

    if (cfg->enable_tx != 0U)
        cr1 |= USART_CR1_TE;
    if (cfg->enable_rx != 0U)
        cr1 |= USART_CR1_RE;

    /* Configure STOP bits. F4 STOP bits are in CR2[13:12]. */
    uint32_t cr2 = 0U;
    if (cfg->stop_bits == UART_STOPBITS_2)
        cr2 |= (2UL << 12U); /* STOP=10 => 2 stop bits */

    /* Configure CR3: no flow control. */
    uint32_t cr3 = 0U;

    /* Apply registers. */
    u->CR1 = cr1;
    u->CR2 = cr2;
    u->CR3 = cr3;
    u->BRR = brr;

    /* Enable USART. */
    u->CR1 |= USART_CR1_UE;

    return UART_STATUS_OK;
}

int uart_send_byte(uart_instance_t inst, uint8_t byte, uint32_t timeout_ms)
{
    USART_TypeDef *u = uart_regs(inst);
    if (u == 0)
        return UART_STATUS_INVALID_PARAM;

    if ((timeout_ms != 0U) && (systick_get_ms() == 0U))
    {
        /* Timeouts rely on SysTick running; best-effort: still allow timeout_ms=0. */
    }

    const int rc = uart_wait_flag_set(u, &u->SR, USART_SR_TXE, timeout_ms);
    if (rc != UART_STATUS_OK)
        return rc;

    /* Writing DR when TXE is set starts transmission. */
    u->DR = (uint32_t)byte;

    return UART_STATUS_OK;
}

int uart_receive_byte(uart_instance_t inst, uint8_t *out_byte, uint32_t timeout_ms)
{
    if (out_byte == 0)
        return UART_STATUS_INVALID_PARAM;

    USART_TypeDef *u = uart_regs(inst);
    if (u == 0)
        return UART_STATUS_INVALID_PARAM;

    const uint32_t start_ms = systick_get_ms();
    while ((u->SR & USART_SR_RXNE) == 0U)
    {
        const uint32_t sr = u->SR;
        const uint32_t err_mask = USART_SR_ORE | USART_SR_FE | USART_SR_NE | USART_SR_PE;
        if ((sr & err_mask) != 0U)
        {
            uart_clear_errors(u);
            return UART_STATUS_UART_ERROR;
        }
        if (timeout_ms != 0U && (systick_get_ms() - start_ms) >= timeout_ms)
            return UART_STATUS_TIMEOUT;
    }

    /* When RXNE is set, DR holds the received byte. */
    const uint32_t sr_after = u->SR;
    const uint32_t err_mask = USART_SR_ORE | USART_SR_FE | USART_SR_NE | USART_SR_PE;
    if ((sr_after & err_mask) != 0U)
    {
        uart_clear_errors(u);
        return UART_STATUS_UART_ERROR;
    }

    *out_byte = (uint8_t)(u->DR & 0xFFU);
    return UART_STATUS_OK;
}

int uart_send_buffer(uart_instance_t inst, const uint8_t *buf, uint32_t len, uint32_t timeout_ms_per_byte)
{
    if (buf == 0 && len != 0U)
        return UART_STATUS_INVALID_PARAM;
    if (len == 0U)
        return UART_STATUS_OK;

    for (uint32_t i = 0; i < len; i++)
    {
        int rc = uart_send_byte(inst, buf[i], timeout_ms_per_byte);
        if (rc != UART_STATUS_OK)
            return rc;
    }

    return UART_STATUS_OK;
}

int uart_receive_buffer(uart_instance_t inst, uint8_t *buf, uint32_t len, uint32_t timeout_ms_per_byte)
{
    if (buf == 0 && len != 0U)
        return UART_STATUS_INVALID_PARAM;
    if (len == 0U)
        return UART_STATUS_OK;

    for (uint32_t i = 0; i < len; i++)
    {
        int rc = uart_receive_byte(inst, &buf[i], timeout_ms_per_byte);
        if (rc != UART_STATUS_OK)
            return rc;
    }

    return UART_STATUS_OK;
}

int uart_flush_rx(uart_instance_t inst)
{
    USART_TypeDef *u = uart_regs(inst);
    if (u == 0)
        return UART_STATUS_INVALID_PARAM;

    /* Drain RX until RXNE is clear. */
    while ((u->SR & USART_SR_RXNE) != 0U)
    {
        (void)u->DR;
    }
    return UART_STATUS_OK;
}

