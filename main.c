#include "stm32l4xx.h"
#include "peripherals.h"
#include "display.h"
#include "bmp280.h"
#include "ultrasonic.h"
#include "i2c.h"
#include "sensor_manager.h"

int main(void)
{
    clock_init();
    timer_init();
    RCC->AHB2ENR |= RCC_AHB2ENR_GPIOBEN;
    GPIOB->MODER &= ~GPIO_MODER_MODE3;
    GPIOB->MODER |=  GPIO_MODER_MODE3_0;
    GPIOB->ODR   &= ~GPIO_ODR_OD3;
    i2c_init();
    hcsr04_init();
    uart_init();

    sensor_manager devices = {0};
    uint32_t last = TIM2->CNT - 100000U;
    for (;;) {
        int32_t distance;
        if (!hcsr04_poll(TIM2->CNT, &last, &distance)) continue;
        sensor_report(&devices, TIM2->CNT, distance);
        GPIOB->ODR ^= GPIO_ODR_OD3;
    }
}
