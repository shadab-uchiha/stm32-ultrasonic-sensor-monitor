/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2027 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "cmsis_os.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
  /* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
I2C_HandleTypeDef hi2c1;

TIM_HandleTypeDef htim2;

UART_HandleTypeDef huart1;

/* Definitions for Range */
osThreadId_t RangeHandle;
const osThreadAttr_t Range_attributes = {
  .name = "Range",
  .stack_size = 384 * 4,
  .priority = (osPriority_t) osPriorityAboveNormal,
};
/* Definitions for Report */
osThreadId_t ReportHandle;
const osThreadAttr_t Report_attributes = {
  .name = "Report",
  .stack_size = 1024 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};
/* USER CODE BEGIN PV */

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_I2C1_Init(void);
static void MX_TIM2_Init(void);
static void MX_USART1_UART_Init(void);
void StartRange(void *argument);
void StartReport(void *argument);

/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
static QueueHandle_t samples;
static TaskHandle_t ranger, writer;
static volatile uint32_t armed_at;
volatile unsigned tx_drops, measurements, reports;
volatile UBaseType_t range_free_words, report_free_words;
uint32_t timer_us(void) { return __HAL_TIM_GET_COUNTER(&htim2); }

void delay_us(uint32_t us)
{
    uint32_t start=timer_us();
    while (timer_us()-start < us) {}
}

void delay_ms(uint32_t ms) { vTaskDelay(pdMS_TO_TICKS(ms)+1U); }

void HAL_UART_TxCpltCallback(UART_HandleTypeDef *u)
{
    if (u != &huart1 || !writer) return;
    BaseType_t wake=pdFALSE;
    vTaskNotifyGiveFromISR(writer,&wake);
    portYIELD_FROM_ISR(wake);
}

// Report owns the buffer until the completion callback or a synchronous abort.
void uart_send_string(const char *s)
{
    writer=xTaskGetCurrentTaskHandle();
    (void)ulTaskNotifyTake(pdTRUE,0);
    if (HAL_UART_Transmit_IT(&huart1,(uint8_t *)s,strlen(s))!=HAL_OK ||
        !ulTaskNotifyTake(pdTRUE,pdMS_TO_TICKS(80))) {
        HAL_UART_AbortTransmit(&huart1);
        ++tx_drops;
    }
}
#define SCL GPIO_PIN_6
#define SDA GPIO_PIN_7

static void release_clock(void)
{
    HAL_GPIO_WritePin(GPIOB,SCL,GPIO_PIN_SET);
    uint32_t start=timer_us();
    while (!HAL_GPIO_ReadPin(GPIOB,SCL) && timer_us()-start<15000U) {}
    delay_us(5);
}

static void i2c_init(void)
{
    HAL_I2C_DeInit(&hi2c1);
    __HAL_RCC_I2C1_CLK_ENABLE();
    GPIO_InitTypeDef pins={.Pin=SCL|SDA,.Mode=GPIO_MODE_OUTPUT_OD,
        .Pull=GPIO_PULLUP,.Speed=GPIO_SPEED_FREQ_HIGH,.Alternate=GPIO_AF4_I2C1};
    HAL_GPIO_WritePin(GPIOB,SCL|SDA,GPIO_PIN_SET);
    HAL_GPIO_Init(GPIOB,&pins);
    release_clock();
    for (int i=0;i<9 && !HAL_GPIO_ReadPin(GPIOB,SDA);++i) {
        HAL_GPIO_WritePin(GPIOB,SCL,GPIO_PIN_RESET);
        delay_us(5);
        release_clock();
    }
    HAL_GPIO_WritePin(GPIOB,SCL,GPIO_PIN_RESET);
    HAL_GPIO_WritePin(GPIOB,SDA,GPIO_PIN_RESET);
    delay_us(5);
    release_clock();
    HAL_GPIO_WritePin(GPIOB,SDA,GPIO_PIN_SET);
    delay_us(5);
    pins.Mode=GPIO_MODE_AF_OD;
    HAL_GPIO_Init(GPIOB,&pins);
    hi2c1.Instance=I2C1;
    hi2c1.Init.Timing=0x30420F13;
    hi2c1.Init.AddressingMode=I2C_ADDRESSINGMODE_7BIT;
    configASSERT(HAL_I2C_Init(&hi2c1)==HAL_OK);
}

static uint8_t result(HAL_StatusTypeDef status)
{
    if (status==HAL_OK) return 0;
    i2c_init();
    return 1;
}

uint8_t i2c_write(uint8_t addr,const uint8_t *data,uint8_t len)
{
    return result(HAL_I2C_Master_Transmit(&hi2c1,addr<<1,(uint8_t *)data,len,30));
}

uint8_t i2c_read(uint8_t addr,uint8_t reg,uint8_t *buf,uint8_t len)
{
    return result(HAL_I2C_Mem_Read(&hi2c1,addr<<1,reg,I2C_MEMADD_SIZE_8BIT,buf,len,30));
}

/* Monitor: math */
static inline int32_t echo_to_mm(uint32_t pulse_us)
{
    if (pulse_us > 38000U) return -1;
    uint32_t mm = (pulse_us * 343U + 1000U) / 2000U;
    return mm >= 20U && mm <= 4000U ? (int32_t)mm : -1;
}
static inline int32_t captured_mm(uint32_t start, uint32_t rise, uint32_t fall,
                                  bool rising_seen, bool overcapture)
{
    if (!rising_seen || overcapture || rise - start >= 30000U ||
        fall - rise >= 38000U) return -1;
    return echo_to_mm(fall - rise);
}
typedef struct {
    uint16_t T1;
    int16_t  T2, T3;
    uint16_t P1;
    int16_t  P2, P3, P4, P5, P6, P7, P8, P9;
} bmp280_calib_t;


 /* Integer compensation based on Bosch BMP280 datasheet equations. */
static inline int32_t bmp280_temperature(const bmp280_calib_t *c, int32_t raw, int32_t *fine)
{
    int64_t delta = (raw >> 4) - c->T1;
    int64_t v1 = (((int64_t)(raw >> 3) - 2 * (int64_t)c->T1) * c->T2) >> 11;
    int64_t v2 = (((delta * delta) >> 12) * c->T3) >> 14;
    *fine = (int32_t)(v1 + v2);
    return (*fine * 5 + 128) >> 8;
}

static inline uint32_t bmp280_pressure(const bmp280_calib_t *c, int32_t raw, int32_t fine)
{
    if (!c->P1 || fine < -205000 || fine > 436000) return 0;
    int64_t v1 = (int64_t)fine - 128000;
    int64_t v2 = v1 * v1 * c->P6;
    v2 += v1 * c->P5 * 131072LL;
    v2 += (int64_t)c->P4 * 34359738368LL;
    v1 = ((v1 * v1 * c->P3) >> 8) + v1 * c->P2 * 4096LL;
    v1 += 140737488355328LL;
    if (v1 <= 0 || v1 > INT64_MAX / c->P1) return 0;
    v1 = (v1 * c->P1) >> 33;
    if (v1 <= 0) return 0;

    int64_t numerator = ((int64_t)1048576 - raw) * 2147483648LL - v2;
    if (numerator > INT64_MAX / 3125 || numerator < INT64_MIN / 3125) return 0;
    int64_t p = numerator * 3125 / v1;
    if (p < 0 || p > 15000000000LL) return 0;
    v1 = ((int64_t)c->P9 * (p >> 13) * (p >> 13)) >> 25;
    v2 = ((int64_t)c->P8 * p) >> 19;
    p = ((p + v1 + v2) >> 8) + (int64_t)c->P7 * 16;
    return p > 0 ? (uint32_t)(p / 256) : 0U;
}
/* End: math */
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

/* Monitor: bmp */
#define BMP280_ADDR 0x76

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

bool bmp280_init(void)
{
    uint8_t id = 0, status;
    if (i2c_read(BMP280_ADDR, 0xD0, &id, 1) || id != 0x58) return false;
    uint32_t start = timer_us();
    do {
        if (i2c_read(BMP280_ADDR, 0xF3, &status, 1)) return false;
        if ((uint32_t)(timer_us() - start) >= 100000U) return false;
    } while (status & 1U);
    if (!bmp280_read_calib()) return false;

    const uint8_t sleep[] = {0xF4, 0x2C};
    const uint8_t config[] = {0xF5, 0x10};
    const uint8_t normal[] = {0xF4, 0x2F};
    if (i2c_write(BMP280_ADDR, sleep, 2)) return false;
    start = timer_us();
    do {
        if (i2c_read(BMP280_ADDR, 0xF3, &status, 1)) return false;
        if ((uint32_t)(timer_us() - start) >= 100000U) return false;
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

bool bmp280_read(int32_t *temperature, uint32_t *pressure)
{
    int32_t raw_pressure, raw_temperature;
    if (!bmp280_read_raw(&raw_pressure, &raw_temperature)) return false;
    *temperature = bmp280_temperature(&bmp_calib, raw_temperature, &bmp_t_fine);
    if (*temperature < -4000 || *temperature > 8500) return false;
    *pressure = bmp280_pressure(&bmp_calib, raw_pressure, bmp_t_fine);
    return *pressure >= 30000U && *pressure <= 110000U;
}
/* End: bmp */

/* Monitor: display */
#define SSD1306_ADDR  0x3C
#define WIDTH         128
#define HEIGHT        64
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
    0xAE, 0x20, 0x00, 0xD5, 0x80, 0xA8, 0x3F, 0xD3, 0x00, 0x40,
    0x8D, 0x14, 0x20, 0x00, 0xA1, 0xC8, 0xDA, 0x12,
    0x81, 0x7F, 0xD9, 0xF1, 0xDB, 0x40, 0xA4, 0xA6
};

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

bool ssd1306_init(void)
{
    for (uint8_t i = 0; i < sizeof(oled_init_cmds); i++)
        if (!ssd1306_cmd(oled_init_cmds[i])) return false;
    return ssd1306_cmd(0xAF);
}

bool ssd1306_refresh(void)
{
    const uint8_t position[] = {0x21, 0, WIDTH - 1, 0x22, 0, 7};
    for (uint8_t i = 0; i < sizeof(position); i++)
        if (!ssd1306_cmd(position[i])) return false;
    for (uint16_t i = 0; i < sizeof(framebuffer); i += 128)
        if (!ssd1306_data(&framebuffer[i], 128)) return false;
    return true;
}

void fb_clear(void) {
    for (uint16_t i = 0; i < sizeof(framebuffer); i++)
        framebuffer[i] = 0;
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

void fb_draw_string(uint8_t x, uint8_t y, const char *str) {
    while (*str && x < WIDTH) {
        fb_draw_char(x, y, *str++);
        x += 6;
        if (x > WIDTH - 6) break;
    }
}
/* End: display */

/* Monitor: manager */
typedef struct {
    bool oled_ok, bmp_ok, started;
    uint32_t last_retry;
} sensor_manager;
void sensor_report(sensor_manager *devices, uint32_t now, int32_t distance_mm);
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

static void show_distance(int32_t distance_mm, char *distance_text)
{
    char cm_text[12];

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
    int32_t temperature;
    uint32_t pressure;
    if (!bmp280_read(&temperature, &pressure)) return false;

    char line[32];
    snprintf(line, sizeof(line), "T:%ld C P:%lu hPa",
             (long)(temperature / 100), (unsigned long)(pressure / 100U));
    fb_draw_string(0, 56, line);
    uart_send_string(line);
    return true;
}

void sensor_report(sensor_manager *devices, uint32_t now, int32_t distance_mm)
{
    if (!devices->started || now - devices->last_retry >= 2000000U) {
        devices->started = true;
        devices->last_retry = now;
        if (!devices->oled_ok) devices->oled_ok = ssd1306_init();
        if (!devices->bmp_ok) devices->bmp_ok = bmp280_init();
    }
    char distance_text[12];
    fb_clear();
    fb_draw_string(0, 0, "SENSOR MONITOR");
    fb_draw_string(0, 16, "Distance:");
    show_distance(distance_mm, distance_text);

    if (!devices->bmp_ok || !show_environment()) {
        devices->bmp_ok = false;
        fb_draw_string(0, 56, "BMP280: NA");
        uart_send_string("BMP280:NA");
    }

    uart_send_string(" D:");
    uart_send_string(distance_text[0] ? distance_text : "NA");
    uart_send_string(distance_text[0] ? "mm\r\n" : "\r\n");

    if (devices->oled_ok) devices->oled_ok = ssd1306_refresh();
}
/* End: manager */
  /* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_I2C1_Init();
  MX_TIM2_Init();
  MX_USART1_UART_Init();
  /* USER CODE BEGIN 2 */

  /* USER CODE END 2 */

  /* Init scheduler */
  osKernelInitialize();

  /* USER CODE BEGIN RTOS_MUTEX */
  /* add mutexes, ... */
  /* USER CODE END RTOS_MUTEX */

  /* USER CODE BEGIN RTOS_SEMAPHORES */
  /* add semaphores, ... */
  /* USER CODE END RTOS_SEMAPHORES */

  /* USER CODE BEGIN RTOS_TIMERS */
  /* start timers, add new ones, ... */
  /* USER CODE END RTOS_TIMERS */

  /* USER CODE BEGIN RTOS_QUEUES */
  samples = xQueueCreate(1, sizeof(int32_t));
  if (!samples) Error_Handler();
  /* USER CODE END RTOS_QUEUES */

  /* Create the thread(s) */
  /* creation of Range */
  RangeHandle = osThreadNew(StartRange, NULL, &Range_attributes);

  /* creation of Report */
  ReportHandle = osThreadNew(StartReport, NULL, &Report_attributes);

  /* USER CODE BEGIN RTOS_THREADS */
  if (!RangeHandle || !ReportHandle) Error_Handler();
  /* USER CODE END RTOS_THREADS */

  /* USER CODE BEGIN RTOS_EVENTS */
  /* add events, ... */
  /* USER CODE END RTOS_EVENTS */

  /* Start scheduler */
  osKernelStart();

  /* We should never get here as control is now taken by the scheduler */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
  }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Configure the main internal regulator output voltage
  */
  if (HAL_PWREx_ControlVoltageScaling(PWR_REGULATOR_VOLTAGE_SCALE1) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_NONE;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_HSI;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_0) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief I2C1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_I2C1_Init(void)
{

  /* USER CODE BEGIN I2C1_Init 0 */

  /* USER CODE END I2C1_Init 0 */

  /* USER CODE BEGIN I2C1_Init 1 */

  /* USER CODE END I2C1_Init 1 */
  hi2c1.Instance = I2C1;
  hi2c1.Init.Timing = 0x30420F13;
  hi2c1.Init.OwnAddress1 = 0;
  hi2c1.Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT;
  hi2c1.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
  hi2c1.Init.OwnAddress2 = 0;
  hi2c1.Init.OwnAddress2Masks = I2C_OA2_NOMASK;
  hi2c1.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
  hi2c1.Init.NoStretchMode = I2C_NOSTRETCH_DISABLE;
  if (HAL_I2C_Init(&hi2c1) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure Analogue filter
  */
  if (HAL_I2CEx_ConfigAnalogFilter(&hi2c1, I2C_ANALOGFILTER_ENABLE) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure Digital filter
  */
  if (HAL_I2CEx_ConfigDigitalFilter(&hi2c1, 0) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN I2C1_Init 2 */

  /* USER CODE END I2C1_Init 2 */

}

/**
  * @brief TIM2 Initialization Function
  * @param None
  * @retval None
  */
static void MX_TIM2_Init(void)
{

  /* USER CODE BEGIN TIM2_Init 0 */

  /* USER CODE END TIM2_Init 0 */

  TIM_ClockConfigTypeDef sClockSourceConfig = {0};
  TIM_MasterConfigTypeDef sMasterConfig = {0};
  TIM_IC_InitTypeDef sConfigIC = {0};

  /* USER CODE BEGIN TIM2_Init 1 */

  /* USER CODE END TIM2_Init 1 */
  htim2.Instance = TIM2;
  htim2.Init.Prescaler = 15;
  htim2.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim2.Init.Period = 4294967295;
  htim2.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim2.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_Base_Init(&htim2) != HAL_OK)
  {
    Error_Handler();
  }
  sClockSourceConfig.ClockSource = TIM_CLOCKSOURCE_INTERNAL;
  if (HAL_TIM_ConfigClockSource(&htim2, &sClockSourceConfig) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_TIM_IC_Init(&htim2) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim2, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sConfigIC.ICPolarity = TIM_INPUTCHANNELPOLARITY_RISING;
  sConfigIC.ICSelection = TIM_ICSELECTION_DIRECTTI;
  sConfigIC.ICPrescaler = TIM_ICPSC_DIV1;
  sConfigIC.ICFilter = 0;
  if (HAL_TIM_IC_ConfigChannel(&htim2, &sConfigIC, TIM_CHANNEL_2) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM2_Init 2 */
  /* Route the falling edge of PA1 to channel 1 internally. */
  sConfigIC.ICSelection = TIM_ICSELECTION_INDIRECTTI;
  sConfigIC.ICPolarity = TIM_INPUTCHANNELPOLARITY_FALLING;
  if (HAL_TIM_IC_ConfigChannel(&htim2, &sConfigIC, TIM_CHANNEL_1) != HAL_OK ||
      HAL_TIM_IC_Start(&htim2, TIM_CHANNEL_2) != HAL_OK ||
      HAL_TIM_IC_Start(&htim2, TIM_CHANNEL_1) != HAL_OK)
    Error_Handler();
  /* USER CODE END TIM2_Init 2 */

}

/**
  * @brief USART1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_USART1_UART_Init(void)
{

  /* USER CODE BEGIN USART1_Init 0 */

  /* USER CODE END USART1_Init 0 */

  /* USER CODE BEGIN USART1_Init 1 */

  /* USER CODE END USART1_Init 1 */
  huart1.Instance = USART1;
  huart1.Init.BaudRate = 9600;
  huart1.Init.WordLength = UART_WORDLENGTH_8B;
  huart1.Init.StopBits = UART_STOPBITS_1;
  huart1.Init.Parity = UART_PARITY_NONE;
  huart1.Init.Mode = UART_MODE_TX_RX;
  huart1.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart1.Init.OverSampling = UART_OVERSAMPLING_16;
  huart1.Init.OneBitSampling = UART_ONE_BIT_SAMPLE_DISABLE;
  huart1.AdvancedInit.AdvFeatureInit = UART_ADVFEATURE_NO_INIT;
  if (HAL_UART_Init(&huart1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN USART1_Init 2 */

  /* USER CODE END USART1_Init 2 */

}

/**
  * @brief GPIO Initialization Function
  * @param None
  * @retval None
  */
static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};
  /* USER CODE BEGIN MX_GPIO_Init_1 */

  /* USER CODE END MX_GPIO_Init_1 */

  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOA, GPIO_PIN_0, GPIO_PIN_RESET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_3, GPIO_PIN_RESET);

  /*Configure GPIO pin : PA0 */
  GPIO_InitStruct.Pin = GPIO_PIN_0;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  /*Configure GPIO pin : PB3 */
  GPIO_InitStruct.Pin = GPIO_PIN_3;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

  /* USER CODE BEGIN MX_GPIO_Init_2 */

  /* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */

/* USER CODE END 4 */

/* USER CODE BEGIN Header_StartRange */
/**
  * @brief  Function implementing the Range thread.
  * @param  argument: Not used
  * @retval None
  */
/* USER CODE END Header_StartRange */
void StartRange(void *argument)
{
  /* USER CODE BEGIN 5 */
    (void)argument;
    ranger = xTaskGetCurrentTaskHandle();
    vTaskDelay(pdMS_TO_TICKS(100));
    TickType_t next = xTaskGetTickCount();
    for (;;) {
        int32_t mm = measure();
        xQueueOverwrite(samples, &mm);
        ++measurements;
        range_free_words = uxTaskGetStackHighWaterMark(NULL);
        vTaskDelayUntil(&next, pdMS_TO_TICKS(100));
    }
  /* USER CODE END 5 */
}

/* USER CODE BEGIN Header_StartReport */
/**
* @brief Function implementing the Report thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_StartReport */
void StartReport(void *argument)
{
  /* USER CODE BEGIN StartReport */
    (void)argument;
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
  /* USER CODE END StartReport */
}

/**
  * @brief  Period elapsed callback in non blocking mode
  * @note   This function is called  when TIM6 interrupt took place, inside
  * HAL_TIM_IRQHandler(). It makes a direct call to HAL_IncTick() to increment
  * a global variable "uwTick" used as application time base.
  * @param  htim : TIM handle
  * @retval None
  */
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
  /* USER CODE BEGIN Callback 0 */

  /* USER CODE END Callback 0 */
  if (htim->Instance == TIM6)
  {
    HAL_IncTick();
  }
  /* USER CODE BEGIN Callback 1 */

  /* USER CODE END Callback 1 */
}

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
