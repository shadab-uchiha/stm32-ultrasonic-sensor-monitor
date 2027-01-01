#include "stm32l4xx_hal.h"
#include "FreeRTOS.h"
#include "peripherals.h"
#include "i2c.h"

static I2C_HandleTypeDef bus;
#define SCL GPIO_PIN_6
#define SDA GPIO_PIN_7

static void release_clock(void)
{
    HAL_GPIO_WritePin(GPIOB,SCL,GPIO_PIN_SET);
    uint32_t start=timer_us();
    while (!HAL_GPIO_ReadPin(GPIOB,SCL) && timer_us()-start<15000U) {}
    delay_us(5);
}

void i2c_init(void)
{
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
    bus.Instance=I2C1;
    bus.Init.Timing=0x30420F13;
    bus.Init.AddressingMode=I2C_ADDRESSINGMODE_7BIT;
    configASSERT(HAL_I2C_Init(&bus)==HAL_OK);
}

static uint8_t result(HAL_StatusTypeDef status)
{
    if (status==HAL_OK) return 0;
    HAL_I2C_DeInit(&bus);
    i2c_init();
    return 1;
}

uint8_t i2c_write(uint8_t addr,const uint8_t *data,uint8_t len)
{
    return result(HAL_I2C_Master_Transmit(&bus,addr<<1,(uint8_t *)data,len,30));
}

uint8_t i2c_read(uint8_t addr,uint8_t reg,uint8_t *buf,uint8_t len)
{
    return result(HAL_I2C_Mem_Read(&bus,addr<<1,reg,I2C_MEMADD_SIZE_8BIT,buf,len,30));
}
