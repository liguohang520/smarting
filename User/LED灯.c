/**
  ******************************************************************************
  * @file    main.c
  * @brief   野火"指南者"开发板：RGB LED 七种颜色循环点亮
  *
  * 硬件连接（依据《野火_指南者原理图_2020-05-06.pdf》LED 章节）：
  *   RGB LED 为共阳接法：公共端接 3V3，三个阴极经限流电阻接 GPIO，
  *   因此 **低电平点亮、高电平熄灭**。
  *     LED_R（红） -> PB0   (TIM3_CH3)
  *     LED_G（绿） -> PB1   (TIM3_CH4)
  *     LED_B（蓝） -> PB5   (TIM3_CH2)
  *
  * 功能：上电后七种颜色依次循环点亮，每种保持 1 秒：
  *   红 -> 绿 -> 蓝 -> 品红(红+蓝) -> 黄(红+绿) -> 青(绿+蓝) -> 白(红+绿+蓝)
  ******************************************************************************
  */

#include "stm32f10x.h"

/* ========== 引脚定义 ========== */
#define LED_R_PORT   GPIOB
#define LED_R_PIN    GPIO_Pin_0
#define LED_G_PORT   GPIOB
#define LED_G_PIN    GPIO_Pin_1
#define LED_B_PORT   GPIOB
#define LED_B_PIN    GPIO_Pin_5
#define LED_CLK      RCC_APB2Periph_GPIOB

/* 共阳：低电平亮，高电平灭 */
#define LED_R(on)    do { if (on) GPIO_ResetBits(LED_R_PORT, LED_R_PIN); \
                          else     GPIO_SetBits(LED_R_PORT, LED_R_PIN); } while (0)
#define LED_G(on)    do { if (on) GPIO_ResetBits(LED_G_PORT, LED_G_PIN); \
                          else     GPIO_SetBits(LED_G_PORT, LED_G_PIN); } while (0)
#define LED_B(on)    do { if (on) GPIO_ResetBits(LED_B_PORT, LED_B_PIN); \
                          else     GPIO_SetBits(LED_B_PORT, LED_B_PIN); } while (0)

/* 每种颜色保持时间（约毫秒） */
#define COLOR_DELAY_MS   1000

/* ========== 粗略毫秒延时（72MHz 主频，volatile 防止被优化掉） ========== */
static void delay_ms(uint32_t ms)
{
    volatile uint32_t i;
    while (ms--)
    {
        for (i = 0; i < 8000; i++)
        {
            /* 空循环 */
        }
    }
}

/* ========== 设置 RGB 三色灯 ========== */
/* 参数：r/g/b 为 1 表示点亮，0 表示熄灭 */
static void LED_SetColor(uint8_t r, uint8_t g, uint8_t b)
{
    LED_R(r);
    LED_G(g);
    LED_B(b);
}

/* ========== GPIO 初始化 ========== */
static void LED_GPIO_Config(void)
{
    GPIO_InitTypeDef gpio;

    RCC_APB2PeriphClockCmd(LED_CLK, ENABLE);

    /* PB0 / PB1 / PB5 推挽输出，初始熄灭（输出高电平） */
    gpio.GPIO_Pin   = LED_R_PIN | LED_G_PIN | LED_B_PIN;
    gpio.GPIO_Mode  = GPIO_Mode_Out_PP;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOB, &gpio);

    GPIO_SetBits(GPIOB, LED_R_PIN | LED_G_PIN | LED_B_PIN);   /* 全灭 */
}

/* ========== 七种颜色序列表 ========== */
/* 每项为 {R, G, B}，1=亮 0=灭 */
static const uint8_t ColorTable[7][3] =
{
    {1, 0, 0},   /* 红 */
    {0, 1, 0},   /* 绿 */
    {0, 0, 1},   /* 蓝 */
    {1, 0, 1},   /* 品红 = 红 + 蓝 */
    {1, 1, 0},   /* 黄   = 红 + 绿 */
    {0, 1, 1},   /* 青   = 绿 + 蓝 */
    {1, 1, 1}    /* 白   = 红 + 绿 + 蓝 */
};

/* ========== 主函数 ========== */
int main(void)
{
    uint8_t i;

    LED_GPIO_Config();

    while (1)
    {
        for (i = 0; i < 7; i++)
        {
            LED_SetColor(ColorTable[i][0], ColorTable[i][1], ColorTable[i][2]);
            delay_ms(COLOR_DELAY_MS);
        }
    }
}
