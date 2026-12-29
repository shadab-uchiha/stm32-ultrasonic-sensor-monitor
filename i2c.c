#include "i2c.h"
#include "stm32l4xx.h"
#include "peripherals.h"
#define I2C_TIMEOUT_US 15000U

static void i2c_pins_set_alternate(void)
{
    GPIOB->MODER &= ~(GPIO_MODER_MODE6 | GPIO_MODER_MODE7);
    GPIOB->MODER |= GPIO_MODER_MODE6_1 | GPIO_MODER_MODE7_1;
    GPIOB->AFR[0] &= ~(GPIO_AFRL_AFSEL6 | GPIO_AFRL_AFSEL7);
    GPIOB->AFR[0] |= (4U << GPIO_AFRL_AFSEL6_Pos) | (4U << GPIO_AFRL_AFSEL7_Pos);
}

static bool i2c_wait_line(uint32_t pin)
{
    uint32_t start = TIM2->CNT;
    while (!(GPIOB->IDR & pin))
        if ((uint32_t)(TIM2->CNT - start) >= I2C_TIMEOUT_US) return false;
    return true;
}

static bool i2c_bus_recovery(void)
{
    I2C1->CR1 &= ~I2C_CR1_PE;
    GPIOB->ODR |= GPIO_ODR_OD6 | GPIO_ODR_OD7;
    GPIOB->MODER &= ~(GPIO_MODER_MODE6 | GPIO_MODER_MODE7);
    GPIOB->MODER |= GPIO_MODER_MODE6_0 | GPIO_MODER_MODE7_0;
    bool ok = i2c_wait_line(GPIO_IDR_ID6);
    for (int i = 0; ok && i < 9 && !(GPIOB->IDR & GPIO_IDR_ID7); i++) {
        GPIOB->ODR &= ~GPIO_ODR_OD6;
        delay_us(5);
        GPIOB->ODR |= GPIO_ODR_OD6;
        ok = i2c_wait_line(GPIO_IDR_ID6);
        delay_us(5);
    }
    if (ok) {
        GPIOB->ODR &= ~GPIO_ODR_OD6;
        GPIOB->ODR &= ~GPIO_ODR_OD7;
        delay_us(5);
        GPIOB->ODR |= GPIO_ODR_OD6;
        ok = i2c_wait_line(GPIO_IDR_ID6);
        GPIOB->ODR |= GPIO_ODR_OD7;
        delay_us(5);
        ok = ok && (GPIOB->IDR & GPIO_IDR_ID7);
    }
    GPIOB->ODR |= GPIO_ODR_OD6 | GPIO_ODR_OD7;
    i2c_pins_set_alternate();
    I2C1->CR1 |= I2C_CR1_PE;
    return ok;
}

void i2c_init(void)
{
    RCC->AHB2ENR |= RCC_AHB2ENR_GPIOBEN;
    RCC->APB1ENR1 |= RCC_APB1ENR1_I2C1EN;
    GPIOB->OTYPER |= GPIO_OTYPER_OT6 | GPIO_OTYPER_OT7;
    GPIOB->OSPEEDR |= GPIO_OSPEEDR_OSPEED6 | GPIO_OSPEEDR_OSPEED7;
    GPIOB->PUPDR &= ~(GPIO_PUPDR_PUPD6 | GPIO_PUPDR_PUPD7);
    GPIOB->PUPDR |= GPIO_PUPDR_PUPD6_0 | GPIO_PUPDR_PUPD7_0;
    i2c_pins_set_alternate();
    I2C1->CR1 &= ~I2C_CR1_PE;
    I2C1->TIMINGR = 0x30420F13;
    I2C1->CR1 |= I2C_CR1_PE;
    i2c_bus_recovery();
}

#define I2C_ERRORS (I2C_ISR_NACKF | I2C_ISR_BERR | I2C_ISR_ARLO | I2C_ISR_OVR)
#define I2C_CLEAR (I2C_ICR_NACKCF | I2C_ICR_BERRCF | I2C_ICR_ARLOCF | I2C_ICR_OVRCF | I2C_ICR_STOPCF)

static bool i2c_wait(uint32_t flag)
{
    uint32_t start = TIM2->CNT;
    do {
        uint32_t status = I2C1->ISR;
        if (status & I2C_ERRORS) return false;
        if (status & flag) return true;
    } while ((uint32_t)(TIM2->CNT - start) < I2C_TIMEOUT_US);
    return false;
}

static bool i2c_begin(void)
{
    uint32_t start = TIM2->CNT;
    while (I2C1->ISR & I2C_ISR_BUSY)
        if ((uint32_t)(TIM2->CNT - start) >= I2C_TIMEOUT_US) {
            i2c_bus_recovery();
            return false;
        }
    I2C1->ICR = I2C_CLEAR;
    return true;
}

static uint8_t i2c_fail(void)
{
    I2C1->ICR = I2C_CLEAR;
    i2c_bus_recovery();
    return 1;
}

uint8_t i2c_write(uint8_t addr, const uint8_t *data, uint8_t len)
{
    if (!len || !i2c_begin()) return 1;
    I2C1->CR2 = ((uint32_t)addr << 1) | ((uint32_t)len << I2C_CR2_NBYTES_Pos) |
                I2C_CR2_AUTOEND | I2C_CR2_START;
    for (uint8_t i = 0; i < len; i++) {
        if (!i2c_wait(I2C_ISR_TXIS)) return i2c_fail();
        I2C1->TXDR = data[i];
    }
    if (!i2c_wait(I2C_ISR_STOPF)) return i2c_fail();
    I2C1->ICR = I2C_ICR_STOPCF;
    return 0;
}

uint8_t i2c_read(uint8_t addr, uint8_t reg, uint8_t *buf, uint8_t len)
{
    if (!len || !i2c_begin()) return 1;
    I2C1->CR2 = ((uint32_t)addr << 1) | (1U << I2C_CR2_NBYTES_Pos) | I2C_CR2_START;
    if (!i2c_wait(I2C_ISR_TXIS)) return i2c_fail();
    I2C1->TXDR = reg;
    if (!i2c_wait(I2C_ISR_TC)) return i2c_fail();
    I2C1->CR2 = ((uint32_t)addr << 1) | ((uint32_t)len << I2C_CR2_NBYTES_Pos) |
                I2C_CR2_RD_WRN | I2C_CR2_AUTOEND | I2C_CR2_START;
    for (uint8_t i = 0; i < len; i++) {
        if (!i2c_wait(I2C_ISR_RXNE)) return i2c_fail();
        buf[i] = (uint8_t)I2C1->RXDR;
    }
    if (!i2c_wait(I2C_ISR_STOPF)) return i2c_fail();
    I2C1->ICR = I2C_ICR_STOPCF;
    return 0;
}
