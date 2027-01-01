#include "stm32l4xx_hal.h"
#include "FreeRTOS.h"
#include "task.h"
#include "peripherals.h"
#include <string.h>

extern TIM_HandleTypeDef htim6;
extern volatile unsigned tx_drops;
static UART_HandleTypeDef uart;
static TaskHandle_t writer;

void TIM6_DAC_IRQHandler(void) { HAL_TIM_IRQHandler(&htim6); }
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *t)
{
    if (t == &htim6) HAL_IncTick();
}

void clock_init(void)
{
    __HAL_RCC_PWR_CLK_ENABLE();
    configASSERT(HAL_PWREx_ControlVoltageScaling(PWR_REGULATOR_VOLTAGE_SCALE1)==HAL_OK);
    RCC_OscInitTypeDef osc = {.OscillatorType=RCC_OSCILLATORTYPE_HSI,
        .HSIState=RCC_HSI_ON,.HSICalibrationValue=RCC_HSICALIBRATION_DEFAULT};
    configASSERT(HAL_RCC_OscConfig(&osc)==HAL_OK);
    RCC_ClkInitTypeDef clk = {.ClockType=RCC_CLOCKTYPE_SYSCLK|RCC_CLOCKTYPE_HCLK|
        RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2,.SYSCLKSource=RCC_SYSCLKSOURCE_HSI,
        .AHBCLKDivider=RCC_SYSCLK_DIV1,.APB1CLKDivider=RCC_HCLK_DIV1,
        .APB2CLKDivider=RCC_HCLK_DIV1};
    configASSERT(HAL_RCC_ClockConfig(&clk,FLASH_LATENCY_0)==HAL_OK);
    configASSERT(HAL_RCC_GetHCLKFreq()==configCPU_CLOCK_HZ);
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();
    GPIO_InitTypeDef pin = {.Pin=GPIO_PIN_0,.Mode=GPIO_MODE_OUTPUT_PP};
    HAL_GPIO_WritePin(GPIOA,GPIO_PIN_0,GPIO_PIN_RESET);
    HAL_GPIO_Init(GPIOA,&pin);
    pin.Pin=GPIO_PIN_3;
    HAL_GPIO_Init(GPIOB,&pin);
}

void delay_us(uint32_t us)
{
    uint32_t start=timer_us();
    while (timer_us()-start < us) {}
}

void delay_ms(uint32_t ms) { vTaskDelay(pdMS_TO_TICKS(ms)+1U); }

void uart_init(void)
{
    __HAL_RCC_USART1_CLK_ENABLE();
    GPIO_InitTypeDef pins = {.Pin=GPIO_PIN_9|GPIO_PIN_10,.Mode=GPIO_MODE_AF_PP,
        .Alternate=GPIO_AF7_USART1,.Pull=GPIO_PULLUP,.Speed=GPIO_SPEED_FREQ_HIGH};
    HAL_GPIO_Init(GPIOA,&pins);
    uart.Instance=USART1;
    uart.Init.BaudRate=9600;
    uart.Init.WordLength=UART_WORDLENGTH_8B;
    uart.Init.Mode=UART_MODE_TX_RX;
    uart.Init.OverSampling=UART_OVERSAMPLING_16;
    configASSERT(HAL_UART_Init(&uart)==HAL_OK);
    HAL_NVIC_SetPriority(USART1_IRQn,7,0);
    HAL_NVIC_EnableIRQ(USART1_IRQn);
}

void USART1_IRQHandler(void) { HAL_UART_IRQHandler(&uart); }

void HAL_UART_TxCpltCallback(UART_HandleTypeDef *u)
{
    if (u != &uart || !writer) return;
    BaseType_t wake=pdFALSE;
    vTaskNotifyGiveFromISR(writer,&wake);
    portYIELD_FROM_ISR(wake);
}

// Report owns the buffer until the completion callback or a synchronous abort.
void uart_send_string(const char *s)
{
    writer=xTaskGetCurrentTaskHandle();
    (void)ulTaskNotifyTake(pdTRUE,0);
    if (HAL_UART_Transmit_IT(&uart,(uint8_t *)s,strlen(s))!=HAL_OK ||
        !ulTaskNotifyTake(pdTRUE,pdMS_TO_TICKS(80))) {
        HAL_UART_AbortTransmit(&uart);
        ++tx_drops;
    }
}
