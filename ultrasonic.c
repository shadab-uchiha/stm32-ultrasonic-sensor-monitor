#include "ultrasonic.h"
#include "stm32l4xx.h"
#include "peripherals.h"
#include "echo.h"

void hcsr04_init(void) {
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

bool hcsr04_poll(uint32_t now, uint32_t *last, int32_t *distance)
{
    static echo_sample sample;
    static bool measuring;
    if (!measuring) {
        if (now - *last < 100000U) return false;
        *last = now;
        if (GPIOA->IDR & GPIO_IDR_ID1) {
            *distance = -1;
            return true;
        }
        GPIOA->BSRR = GPIO_ODR_OD0 << 16;
        delay_us(2);
        GPIOA->BSRR = GPIO_ODR_OD0;
        delay_us(10);
        GPIOA->BSRR = GPIO_ODR_OD0 << 16;
        sample = (echo_sample){ECHO_RISE, TIM2->CNT, -1};
        measuring = true;
        return false;
    }
    echo_poll(&sample, now, (GPIOA->IDR & GPIO_IDR_ID1) != 0);
    if (sample.phase != ECHO_DONE) return false;
    *distance = sample.distance_mm;
    measuring = false;
    return true;
}
