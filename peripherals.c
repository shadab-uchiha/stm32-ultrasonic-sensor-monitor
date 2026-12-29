#include "peripherals.h"
#include "stm32l4xx.h"

void timer_init(void)
{
    RCC->APB1ENR1 |= RCC_APB1ENR1_TIM2EN;
    TIM2->PSC = 15U;
    TIM2->ARR = 0xFFFFFFFFU;
    TIM2->EGR = TIM_EGR_UG;
    TIM2->CR1 = TIM_CR1_CEN;
}

void delay_us(uint32_t us)
{
    uint32_t start = TIM2->CNT;
    while ((uint32_t)(TIM2->CNT - start) < us) {}
}

void delay_ms(uint32_t ms)
{
    while (ms--) delay_us(1000U);
}

void clock_init(void) {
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

void uart_init(void) {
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

void uart_send_string(const char *s) {
    while (*s) uart_send_char(*s++);
}
