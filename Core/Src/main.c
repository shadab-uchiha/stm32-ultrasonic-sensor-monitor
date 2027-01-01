#include "stm32l4xx.h"
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "peripherals.h"
#include "i2c.h"
#include "sensor_manager.h"
#include "capture.h"

static StaticTask_t range_tcb, report_tcb, idle_tcb;
static StackType_t range_stack[384], report_stack[1024], idle_stack[configMINIMAL_STACK_SIZE];
static StaticQueue_t sample_control;
static uint8_t sample_bytes[sizeof(int32_t)];
static QueueHandle_t samples;
static TaskHandle_t ranger;
static volatile uint32_t armed_at;
volatile unsigned fault_line, tx_drops, measurements, reports;
volatile UBaseType_t range_free_words, report_free_words;

void monitor_fault(unsigned line)
{
    __disable_irq();
    fault_line = line;
    for (;;) { __NOP(); }
}

void vApplicationStackOverflowHook(TaskHandle_t task, char *name)
{
    (void)task;
    (void)name;
    monitor_fault(__LINE__);
}

void vApplicationGetIdleTaskMemory(StaticTask_t **tcb, StackType_t **stack, uint32_t *size)
{
    *tcb = &idle_tcb;
    *stack = idle_stack;
    *size = configMINIMAL_STACK_SIZE;
}

void vApplicationIdleHook(void) { __WFI(); }

TIM_HandleTypeDef htim2;

uint32_t timer_us(void) { return __HAL_TIM_GET_COUNTER(&htim2); }

static void capture_init(void)
{
    __HAL_RCC_TIM2_CLK_ENABLE();
    GPIO_InitTypeDef pin = {.Pin=GPIO_PIN_1, .Mode=GPIO_MODE_AF_PP,
        .Pull=GPIO_PULLDOWN, .Alternate=GPIO_AF1_TIM2};
    HAL_GPIO_Init(GPIOA, &pin);
    htim2.Instance = TIM2;
    htim2.Init.Prescaler = 15;
    htim2.Init.Period = UINT32_MAX;
    configASSERT(HAL_TIM_IC_Init(&htim2) == HAL_OK);
    TIM_IC_InitTypeDef ic = {.ICSelection=TIM_ICSELECTION_DIRECTTI,
        .ICPolarity=TIM_INPUTCHANNELPOLARITY_RISING};
    configASSERT(HAL_TIM_IC_ConfigChannel(&htim2,&ic,TIM_CHANNEL_2)==HAL_OK);
    ic.ICSelection = TIM_ICSELECTION_INDIRECTTI;
    ic.ICPolarity = TIM_INPUTCHANNELPOLARITY_FALLING;
    configASSERT(HAL_TIM_IC_ConfigChannel(&htim2,&ic,TIM_CHANNEL_1)==HAL_OK);
    configASSERT(HAL_TIM_IC_Start(&htim2,TIM_CHANNEL_2)==HAL_OK);
    configASSERT(HAL_TIM_IC_Start(&htim2,TIM_CHANNEL_1)==HAL_OK);
    HAL_NVIC_SetPriority(TIM2_IRQn,6,0);
    HAL_NVIC_EnableIRQ(TIM2_IRQn);
}

void TIM2_IRQHandler(void) { HAL_TIM_IRQHandler(&htim2); }

void HAL_TIM_IC_CaptureCallback(TIM_HandleTypeDef *t)
{
    if (t != &htim2 || t->Channel != HAL_TIM_ACTIVE_CHANNEL_1) return;
    __HAL_TIM_DISABLE_IT(t,TIM_IT_CC1);
    bool seen = __HAL_TIM_GET_FLAG(t,TIM_FLAG_CC2);
    uint32_t rise = HAL_TIM_ReadCapturedValue(t,TIM_CHANNEL_2);
    uint32_t fall = HAL_TIM_ReadCapturedValue(t,TIM_CHANNEL_1);
    bool overflow = __HAL_TIM_GET_FLAG(t,TIM_FLAG_CC1OF) ||
                    __HAL_TIM_GET_FLAG(t,TIM_FLAG_CC2OF);
    int32_t mm = captured_mm(armed_at,rise,fall,seen,overflow);
    BaseType_t wake = pdFALSE;
    xTaskNotifyFromISR(ranger,mm < 0 ? 0U : (uint32_t)mm,eSetValueWithOverwrite,&wake);
    portYIELD_FROM_ISR(wake);
}

static int32_t measure(void)
{
    uint32_t value = 0;
    (void)xTaskNotifyWait(0,UINT32_MAX,&value,0);
    if (HAL_GPIO_ReadPin(GPIOA,GPIO_PIN_1)==GPIO_PIN_SET) return -1;
    taskENTER_CRITICAL();
    HAL_GPIO_WritePin(GPIOA,GPIO_PIN_0,GPIO_PIN_RESET);
    delay_us(2);
    HAL_GPIO_WritePin(GPIOA,GPIO_PIN_0,GPIO_PIN_SET);
    delay_us(10);
    HAL_GPIO_WritePin(GPIOA,GPIO_PIN_0,GPIO_PIN_RESET);
    // Keep TIM2 running for the I2C and sensor deadlines between pings.
    __HAL_TIM_CLEAR_FLAG(&htim2,TIM_FLAG_CC1|TIM_FLAG_CC2|TIM_FLAG_CC1OF|TIM_FLAG_CC2OF);
    armed_at = timer_us();
    __HAL_TIM_ENABLE_IT(&htim2,TIM_IT_CC1);
    taskEXIT_CRITICAL();
    BaseType_t ready = xTaskNotifyWait(0,UINT32_MAX,&value,pdMS_TO_TICKS(70));
    taskENTER_CRITICAL();
    __HAL_TIM_DISABLE_IT(&htim2,TIM_IT_CC1);
    HAL_NVIC_ClearPendingIRQ(TIM2_IRQn);
    taskEXIT_CRITICAL();
    return ready && value ? (int32_t)value : -1;
}
static void range_task(void *arg)
{
    (void)arg;
    vTaskDelay(pdMS_TO_TICKS(100));
    TickType_t next = xTaskGetTickCount();
    for (;;) {
        int32_t mm = measure();
        xQueueOverwrite(samples, &mm);
        ++measurements;
        range_free_words = uxTaskGetStackHighWaterMark(NULL);
        vTaskDelayUntil(&next, pdMS_TO_TICKS(100));
    }
}

static void report_task(void *arg)
{
    (void)arg;
    sensor_manager devices = {0};
    int32_t mm;
    i2c_init();
    for (;;) {
        if (xQueueReceive(samples, &mm, portMAX_DELAY) == pdPASS) {
            sensor_report(&devices, timer_us(), mm);
            HAL_GPIO_TogglePin(GPIOB, GPIO_PIN_3);
            ++reports;
            report_free_words = uxTaskGetStackHighWaterMark(NULL);
        }
    }
}

int main(void)
{
    configASSERT(HAL_Init() == HAL_OK);
    clock_init();
    uart_init();
    capture_init();
    samples = xQueueCreateStatic(1, sizeof(int32_t), sample_bytes, &sample_control);
    configASSERT(samples);
    ranger = xTaskCreateStatic(range_task, "Range", 384, NULL, 3, range_stack, &range_tcb);
    TaskHandle_t reporter = xTaskCreateStatic(report_task, "Report", 1024, NULL, 2,
                                               report_stack, &report_tcb);
    configASSERT(ranger && reporter);
    vTaskStartScheduler();
    monitor_fault(__LINE__);
}
