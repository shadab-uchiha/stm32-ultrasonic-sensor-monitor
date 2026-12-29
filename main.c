#include "stm32l4xx.h"
#include "distance_math.h"
#include "bmp280_math.h"
#include <stdbool.h>
#include <stdio.h>
#include <stdint.h>

#define SSD1306_ADDR  0x3C
#define WIDTH         128
#define HEIGHT        64
#define I2C_TIMEOUT_US 15000U
#define BMP280_ADDR   0x76

static const uint8_t font5x7[][5] = {
    {0x00,0x00,0x00,0x00,0x00},{0x00,0x00,0x5F,0x00,0x00},{0x00,0x07,0x00,0x07,0x00},
    {0x14,0x7F,0x14,0x7F,0x14},{0x24,0x2A,0x7F,0x2A,0x12},{0x23,0x13,0x08,0x64,0x62},
    {0x36,0x49,0x55,0x22,0x50},{0x00,0x05,0x03,0x00,0x00},{0x00,0x1C,0x22,0x41,0x00},
    {0x00,0x41,0x22,0x1C,0x00},{0x08,0x2A,0x1C,0x2A,0x08},{0x08,0x08,0x3E,0x08,0x08},
    {0x00,0x50,0x30,0x00,0x00},{0x08,0x08,0x08,0x08,0x08},{0x00,0x60,0x60,0x00,0x00},
    {0x20,0x10,0x08,0x04,0x02},{0x3E,0x51,0x49,0x45,0x3E},{0x00,0x42,0x7F,0x40,0x00},
    {0x42,0x61,0x51,0x49,0x46},{0x21,0x41,0x45,0x4B,0x31},{0x18,0x14,0x12,0x7F,0x10},
    {0x27,0x45,0x45,0x45,0x39},{0x3C,0x4A,0x49,0x49,0x30},{0x01,0x71,0x09,0x05,0x03},
    {0x36,0x49,0x49,0x49,0x36},{0x06,0x49,0x49,0x29,0x1E},{0x00,0x36,0x36,0x00,0x00},
    {0x00,0x56,0x36,0x00,0x00},{0x00,0x08,0x14,0x22,0x41},{0x14,0x14,0x14,0x14,0x14},
    {0x41,0x22,0x14,0x08,0x00},{0x02,0x01,0x51,0x09,0x06},{0x32,0x49,0x79,0x41,0x3E},
    {0x7E,0x11,0x11,0x11,0x7E},{0x7F,0x49,0x49,0x49,0x36},{0x3E,0x41,0x41,0x41,0x22},
    {0x7F,0x41,0x41,0x22,0x1C},{0x7F,0x49,0x49,0x49,0x41},{0x7F,0x09,0x09,0x01,0x01},
    {0x3E,0x41,0x41,0x51,0x32},{0x7F,0x08,0x08,0x08,0x7F},{0x00,0x41,0x7F,0x41,0x00},
    {0x20,0x40,0x41,0x3F,0x01},{0x7F,0x08,0x14,0x22,0x41},{0x7F,0x40,0x40,0x40,0x40},
    {0x7F,0x02,0x04,0x02,0x7F},{0x7F,0x04,0x08,0x10,0x7F},{0x3E,0x41,0x41,0x41,0x3E},
    {0x7F,0x09,0x09,0x09,0x06},{0x3E,0x41,0x51,0x21,0x5E},{0x7F,0x09,0x19,0x29,0x46},
    {0x46,0x49,0x49,0x49,0x31},{0x01,0x01,0x7F,0x01,0x01},{0x3F,0x40,0x40,0x40,0x3F},
    {0x1F,0x20,0x40,0x20,0x1F},{0x7F,0x20,0x18,0x20,0x7F},{0x63,0x14,0x08,0x14,0x63},
    {0x03,0x04,0x78,0x04,0x03},{0x61,0x51,0x49,0x45,0x43},{0x00,0x00,0x7F,0x41,0x41},
    {0x02,0x04,0x08,0x10,0x20},{0x41,0x41,0x7F,0x00,0x00},{0x04,0x02,0x01,0x02,0x04},
    {0x40,0x40,0x40,0x40,0x40},{0x00,0x01,0x02,0x04,0x00},{0x20,0x54,0x54,0x54,0x78},
    {0x7F,0x48,0x44,0x44,0x38},{0x38,0x44,0x44,0x44,0x20},{0x38,0x44,0x44,0x48,0x7F},
    {0x38,0x54,0x54,0x54,0x18},{0x08,0x7E,0x09,0x01,0x02},{0x08,0x14,0x54,0x54,0x3C},
    {0x7F,0x08,0x04,0x04,0x78},{0x00,0x44,0x7D,0x40,0x00},{0x20,0x40,0x44,0x3D,0x00},
    {0x00,0x7F,0x10,0x28,0x44},{0x00,0x41,0x7F,0x40,0x00},{0x7C,0x04,0x18,0x04,0x78},
    {0x7C,0x08,0x04,0x04,0x78},{0x38,0x44,0x44,0x44,0x38},{0x7C,0x14,0x14,0x14,0x08},
    {0x08,0x14,0x14,0x18,0x7C},{0x7C,0x08,0x04,0x04,0x08},{0x48,0x54,0x54,0x54,0x20},
    {0x04,0x3F,0x44,0x40,0x20},{0x3C,0x40,0x40,0x20,0x7C},{0x1C,0x20,0x40,0x20,0x1C},
    {0x3C,0x40,0x30,0x40,0x3C},{0x44,0x28,0x10,0x28,0x44},{0x0C,0x50,0x50,0x50,0x3C},
    {0x44,0x64,0x54,0x4C,0x44},{0x00,0x08,0x36,0x41,0x00},{0x00,0x00,0x7F,0x00,0x00},
    {0x00,0x41,0x36,0x08,0x00},{0x08,0x08,0x2A,0x1C,0x08}
};

static uint8_t framebuffer[WIDTH * HEIGHT / 8];

static const uint8_t oled_init_cmds[] = {
    0xAE, 0xD5, 0x80, 0xA8, 0x3F, 0xD3, 0x00, 0x40,
    0x8D, 0x14, 0x20, 0x00, 0xA1, 0xC8, 0xDA, 0x12,
    0x81, 0x7F, 0xD9, 0xF1, 0xDB, 0x40, 0xA4, 0xA6
};

static void timer_init(void)
{
    RCC->APB1ENR1 |= RCC_APB1ENR1_TIM2EN;
    TIM2->PSC = 15U;
    TIM2->ARR = 0xFFFFFFFFU;
    TIM2->EGR = TIM_EGR_UG;
    TIM2->CR1 = TIM_CR1_CEN;
}

static void delay_us(uint32_t us)
{
    uint32_t start = TIM2->CNT;
    while ((uint32_t)(TIM2->CNT - start) < us) {}
}

static void delay_ms(uint32_t ms)
{
    while (ms--) delay_us(1000U);
}

static void led_init(void) {
    RCC->AHB2ENR |= RCC_AHB2ENR_GPIOBEN;
    GPIOB->MODER &= ~GPIO_MODER_MODE3;
    GPIOB->MODER |=  GPIO_MODER_MODE3_0;
    GPIOB->ODR   &= ~GPIO_ODR_OD3;
}

static void led_blink(int count) {
    for (int i = 0; i < count; i++) {
        GPIOB->ODR |= GPIO_ODR_OD3;
        for (volatile uint32_t j = 0; j < 400000; j++);
        GPIOB->ODR &= ~GPIO_ODR_OD3;
        for (volatile uint32_t j = 0; j < 400000; j++);
    }
}

static void check_reset_cause(void) {
    led_init();
    uint32_t csr = RCC->CSR;
    RCC->CSR |= RCC_CSR_RMVF;

    if (csr & RCC_CSR_IWDGRSTF) { led_blink(2); delay_ms(1000); }
    if (csr & RCC_CSR_BORRSTF)  { led_blink(3); delay_ms(1000); }
    if (csr & RCC_CSR_PINRSTF)  { led_blink(4); delay_ms(1000); }
    if (csr & RCC_CSR_SFTRSTF)  { led_blink(5); delay_ms(1000); }
}

static void clock_init(void) {
    RCC->APB1ENR1 |= RCC_APB1ENR1_PWREN;
    PWR->CR1 &= ~PWR_CR1_VOS;
    PWR->CR1 |=  PWR_CR1_VOS_0;

    FLASH->ACR &= ~FLASH_ACR_LATENCY;
    FLASH->ACR |=  FLASH_ACR_LATENCY_0WS;
    while ((FLASH->ACR & FLASH_ACR_LATENCY) != FLASH_ACR_LATENCY_0WS);

    RCC->CR |= RCC_CR_HSION;
    while (!(RCC->CR & RCC_CR_HSIRDY));

    RCC->CFGR &= ~RCC_CFGR_SW;
    RCC->CFGR |=  RCC_CFGR_SW_HSI;
    while ((RCC->CFGR & RCC_CFGR_SWS) != RCC_CFGR_SWS_HSI);

    RCC->CCIPR &= ~RCC_CCIPR_I2C1SEL;
}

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

static void i2c_init(void)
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

static uint8_t i2c_write(uint8_t addr, const uint8_t *data, uint8_t len)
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

static uint8_t i2c_read(uint8_t addr, uint8_t reg, uint8_t *buf, uint8_t len)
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

static bool ssd1306_cmd(uint8_t cmd)
{
    uint8_t buf[2] = {0x00, cmd};
    return i2c_write(SSD1306_ADDR, buf, 2) == 0;
}

static bool ssd1306_data(const uint8_t *data, uint8_t len)
{
    if (len > 128U) return false;
    uint8_t buf[129];
    buf[0] = 0x40;
    for (uint8_t i = 0; i < len; i++) buf[i + 1] = data[i];
    return i2c_write(SSD1306_ADDR, buf, len + 1U) == 0;
}

static bool ssd1306_init(void)
{
    for (uint8_t i = 0; i < sizeof(oled_init_cmds); i++)
        if (!ssd1306_cmd(oled_init_cmds[i])) return false;
    return ssd1306_cmd(0xAF);
}

static bool ssd1306_refresh(void)
{
    const uint8_t position[] = {0x21, 0, WIDTH - 1, 0x22, 0, 7};
    for (uint8_t i = 0; i < sizeof(position); i++)
        if (!ssd1306_cmd(position[i])) return false;
    for (uint16_t i = 0; i < sizeof(framebuffer); i += 128)
        if (!ssd1306_data(&framebuffer[i], 128)) return false;
    return true;
}

static void fb_clear(void) {
    for (uint16_t i = 0; i < sizeof(framebuffer); i++)
        framebuffer[i] = 0;
}

static void fb_clear_bottom(void) {
    for (uint8_t page = 4; page <= 7; page++)
        for (uint8_t x = 0; x < WIDTH; x++)
            framebuffer[x + page * WIDTH] = 0;
}

static void fb_draw_char(uint8_t x, uint8_t y, char c) {
    if (y >= HEIGHT || x >= WIDTH) return;
    if (c < 32 || c > 126) c = '?';
    uint8_t index = c - 32;
    uint8_t page  = y / 8;

    for (uint8_t col = 0; col < 5; col++) {
        if (x + col < WIDTH)
            framebuffer[x + col + page * WIDTH] = font5x7[index][col];
    }
    if (x + 5 < WIDTH)
        framebuffer[x + 5 + page * WIDTH] = 0x00;
}

static void fb_draw_string(uint8_t x, uint8_t y, const char *str) {
    while (*str) {
        fb_draw_char(x, y, *str++);
        x += 6;
        if (x > WIDTH - 6) break;
    }
}

static void int_to_str(int32_t val, char *buf)
{
    uint32_t n = val < 0 ? 0U - (uint32_t)val : (uint32_t)val;
    if (val < 0) *buf++ = '-';
    char reversed[10];
    unsigned count = 0;
    do {
        reversed[count++] = (char)('0' + n % 10U);
        n /= 10U;
    } while (n);
    while (count) *buf++ = reversed[--count];
    *buf = '\0';
}

static void hcsr04_init(void) {
    RCC->AHB2ENR |= RCC_AHB2ENR_GPIOAEN;

    GPIOA->MODER   &= ~GPIO_MODER_MODE0;
    GPIOA->MODER   |=  GPIO_MODER_MODE0_0;
    GPIOA->OTYPER  &= ~GPIO_OTYPER_OT0;
    GPIOA->OSPEEDR |=  GPIO_OSPEEDR_OSPEED0;
    GPIOA->ODR     &= ~GPIO_ODR_OD0;

    GPIOA->MODER &= ~GPIO_MODER_MODE1;
    GPIOA->PUPDR &= ~GPIO_PUPDR_PUPD1;
    GPIOA->PUPDR |=  GPIO_PUPDR_PUPD1_1;
}

static int32_t hcsr04_read_mm(void)
{
    if (GPIOA->IDR & GPIO_IDR_ID1) return -1;
    GPIOA->ODR &= ~GPIO_ODR_OD0;
    delay_us(2);
    GPIOA->ODR |= GPIO_ODR_OD0;
    delay_us(10);
    GPIOA->ODR &= ~GPIO_ODR_OD0;

    uint32_t start = TIM2->CNT;
    while (!(GPIOA->IDR & GPIO_IDR_ID1))
        if ((uint32_t)(TIM2->CNT - start) >= 30000U) return -1;

    start = TIM2->CNT;
    while (GPIOA->IDR & GPIO_IDR_ID1)
        if ((uint32_t)(TIM2->CNT - start) >= 38000U) return -1;

    uint32_t pulse_us = TIM2->CNT - start;
    return echo_to_mm(pulse_us);
}

static bmp280_calib_t bmp_calib;
static int32_t bmp_t_fine;

static bool bmp280_read_calib(void) {
    uint8_t b[24];
    if (i2c_read(BMP280_ADDR, 0x88, b, 24)) return false;

    bmp_calib.T1 = (uint16_t)(b[0]  | (b[1]  << 8));
    bmp_calib.T2 = (int16_t) (b[2]  | (b[3]  << 8));
    bmp_calib.T3 = (int16_t) (b[4]  | (b[5]  << 8));
    bmp_calib.P1 = (uint16_t)(b[6]  | (b[7]  << 8));
    bmp_calib.P2 = (int16_t) (b[8]  | (b[9]  << 8));
    bmp_calib.P3 = (int16_t) (b[10] | (b[11] << 8));
    bmp_calib.P4 = (int16_t) (b[12] | (b[13] << 8));
    bmp_calib.P5 = (int16_t) (b[14] | (b[15] << 8));
    bmp_calib.P6 = (int16_t) (b[16] | (b[17] << 8));
    bmp_calib.P7 = (int16_t) (b[18] | (b[19] << 8));
    bmp_calib.P8 = (int16_t) (b[20] | (b[21] << 8));
    bmp_calib.P9 = (int16_t) (b[22] | (b[23] << 8));
    return bmp_calib.T1 != 0 && bmp_calib.P1 != 0 && bmp_calib.T1 != 0xFFFFU && bmp_calib.P1 != 0xFFFFU;
}

static bool bmp280_init(void)
{
    uint8_t id = 0, status;
    if (i2c_read(BMP280_ADDR, 0xD0, &id, 1) || id != 0x58) return false;
    uint32_t start = TIM2->CNT;
    do {
        if (i2c_read(BMP280_ADDR, 0xF3, &status, 1)) return false;
        if ((uint32_t)(TIM2->CNT - start) >= 100000U) return false;
    } while (status & 1U);
    if (!bmp280_read_calib()) return false;

    const uint8_t sleep[] = {0xF4, 0x2C};
    const uint8_t config[] = {0xF5, 0x10};
    const uint8_t normal[] = {0xF4, 0x2F};
    if (i2c_write(BMP280_ADDR, sleep, 2)) return false;
    start = TIM2->CNT;
    do {
        if (i2c_read(BMP280_ADDR, 0xF3, &status, 1)) return false;
        if ((uint32_t)(TIM2->CNT - start) >= 100000U) return false;
    } while (status & 8U);
    if (i2c_write(BMP280_ADDR, config, 2) ||
        i2c_write(BMP280_ADDR, normal, 2)) return false;
    delay_ms(50);
    return true;
}

static bool bmp280_read_raw(int32_t *raw_press, int32_t *raw_temp)
{
    uint8_t b[6];
    if (i2c_read(BMP280_ADDR, 0xF7, b, 6)) return false;
    *raw_press = ((int32_t)b[0] << 12) | ((int32_t)b[1] << 4) | (b[2] >> 4);
    *raw_temp = ((int32_t)b[3] << 12) | ((int32_t)b[4] << 4) | (b[5] >> 4);
    return *raw_press != 0x80000 && *raw_temp != 0x80000;
}

static void uart_init(void) {
    RCC->AHB2ENR |= RCC_AHB2ENR_GPIOAEN;
    RCC->APB2ENR |= RCC_APB2ENR_USART1EN;

    GPIOA->MODER   &= ~(GPIO_MODER_MODE9 | GPIO_MODER_MODE10);
    GPIOA->MODER   |=  (GPIO_MODER_MODE9_1 | GPIO_MODER_MODE10_1);
    GPIOA->AFR[1]  &= ~(GPIO_AFRH_AFSEL9 | GPIO_AFRH_AFSEL10);
    GPIOA->AFR[1]  |=  (7U << GPIO_AFRH_AFSEL9_Pos) | (7U << GPIO_AFRH_AFSEL10_Pos);
    GPIOA->OSPEEDR |=  GPIO_OSPEEDR_OSPEED9 | GPIO_OSPEEDR_OSPEED10;
    GPIOA->PUPDR   &= ~(GPIO_PUPDR_PUPD9 | GPIO_PUPDR_PUPD10);
    GPIOA->PUPDR   |=  GPIO_PUPDR_PUPD10_0;

    USART1->CR1 &= ~USART_CR1_UE;
    USART1->BRR  = 16000000UL / 9600UL;
    USART1->CR1 |= USART_CR1_TE | USART_CR1_RE;
    USART1->CR1 |= USART_CR1_UE;
}

static void uart_send_char(char c) {
    uint32_t start = TIM2->CNT;
    while (!(USART1->ISR & USART_ISR_TXE)) {
        if ((uint32_t)(TIM2->CNT - start) >= 20000U) return;
    }
    USART1->TDR = c;
}

static void uart_send_string(const char *s) {
    while (*s) uart_send_char(*s++);
}

static void show_distance(int32_t distance_mm, char *distance_text)
{
    char cm_text[12];
    fb_clear_bottom();

    if (distance_mm < 0) {
        fb_draw_string(0, 32, "Out of range");
        distance_text[0] = '\0';
        return;
    }

    int_to_str(distance_mm, distance_text);
    fb_draw_string(0, 32, distance_text);
    fb_draw_string(60, 32, "mm");

    int_to_str(distance_mm / 10, cm_text);
    fb_draw_string(0, 48, cm_text);
    fb_draw_string(60, 48, "cm");
}

static bool show_environment(void)
{
    int32_t raw_pressure, raw_temperature;
    if (!bmp280_read_raw(&raw_pressure, &raw_temperature)) return false;

    int32_t temperature = bmp280_temperature(&bmp_calib, raw_temperature, &bmp_t_fine);
    if (temperature < -4000 || temperature > 8500) return false;
    uint32_t pressure = bmp280_pressure(&bmp_calib, raw_pressure, bmp_t_fine);
    if (pressure < 30000U || pressure > 110000U) return false;

    char line[32];
    snprintf(line, sizeof(line), "T:%ld C P:%lu hPa",
             (long)(temperature / 100), (unsigned long)(pressure / 100U));
    fb_draw_string(0, 56, line);
    uart_send_string(line);
    return true;
}

int main(void)
{
    clock_init();
    timer_init();
    check_reset_cause();
    i2c_init();
    hcsr04_init();
    uart_init();

    bool oled_ok = false;
    bool bmp_ok = false;
    uint32_t last_retry = TIM2->CNT - 2000000U;

    while (1) {
        if ((uint32_t)(TIM2->CNT - last_retry) >= 2000000U) {
            if (!oled_ok) oled_ok = ssd1306_init();
            if (!bmp_ok) bmp_ok = bmp280_init();
            last_retry = TIM2->CNT;
        }

        int32_t distance_mm = hcsr04_read_mm();
        char distance_text[12];
        fb_clear();
        fb_draw_string(0, 0, "SENSOR MONITOR");
        fb_draw_string(0, 16, "Distance:");
        show_distance(distance_mm, distance_text);

        if (!bmp_ok || !show_environment()) {
            bmp_ok = false;
            fb_draw_string(0, 56, "BMP280: NA");
            uart_send_string("BMP280:NA");
        }

        uart_send_string(" D:");
        uart_send_string(distance_text[0] ? distance_text : "NA");
        uart_send_string("mm\r\n");

        if (oled_ok) oled_ok = ssd1306_refresh();
        GPIOB->ODR ^= GPIO_ODR_OD3;
        delay_ms(100);
    }
}

