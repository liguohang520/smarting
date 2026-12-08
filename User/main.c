/**
  ******************************************************************************
  * @file    main.c
  * @brief   野火"指南者"开发板：按 K1 让蜂鸣器"三响一停"
  *
  * 硬件连接（依据《野火_指南者原理图_2020-05-06.pdf》）：
  *   蜂鸣器 BEEP -> PA8
  *      PA8 经 R19(1K) 接 NPN 三极管 Q4 基极，Q4 发射极接地，
  *      集电极接蜂鸣器负极，蜂鸣器正极接 3V3。
  *      => PA8 输出高电平时蜂鸣器响，低电平不响。
  *   按键 K1(KEY1) -> PA0
  *      PA0 经 R7(1K) 接按键，按键另一端接 3V3；
  *      PA0 另有 R4(4.7K) 下拉到 GND。
  *      => K1 按下时 PA0 为高电平，松开时为低电平。
  *
  * 功能：每次按下 K1，蜂鸣器"嘀-嘀-嘀"响三声后停止；
  *       松开按键后可再次触发。
  ******************************************************************************
  */

#include "stm32f10x.h"

/* ========== 引脚定义 ========== */
#define BEEP_PORT        GPIOA
#define BEEP_PIN         GPIO_Pin_8
#define BEEP_CLK         RCC_APB2Periph_GPIOA

#define KEY1_PORT        GPIOA
#define KEY1_PIN         GPIO_Pin_0
#define KEY1_CLK         RCC_APB2Periph_GPIOA

#define BEEP_ON()        GPIO_SetBits(BEEP_PORT, BEEP_PIN)
#define BEEP_OFF()       GPIO_ResetBits(BEEP_PORT, BEEP_PIN)
#define KEY1_DOWN()      (GPIO_ReadInputDataBit(KEY1_PORT, KEY1_PIN) == Bit_SET)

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

/* ========== GPIO 初始化 ========== */
static void GPIO_Config(void)
{
    GPIO_InitTypeDef gpio;

    RCC_APB2PeriphClockCmd(BEEP_CLK | KEY1_CLK, ENABLE);

    /* PA8：推挽输出，控制蜂鸣器 */
    gpio.GPIO_Pin   = BEEP_PIN;
    gpio.GPIO_Mode  = GPIO_Mode_Out_PP;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(BEEP_PORT, &gpio);
    BEEP_OFF();

    /* PA0：浮空输入（外部 R4 4.7K 已下拉到 GND） */
    gpio.GPIO_Pin  = KEY1_PIN;
    gpio.GPIO_Mode = GPIO_Mode_IN_FLOATING;
    GPIO_Init(KEY1_PORT, &gpio);
}

/* ========== 蜂鸣器：响三声后停止 ========== */
static void Beep_ThreeTimes(void)
{
    uint8_t i;

    for (i = 0; i < 3; i++)
    {
        BEEP_ON();
        delay_ms(200);   /* 响 200ms */
        BEEP_OFF();
        delay_ms(200);   /* 停 200ms */
    }
}

/* ========== 主函数 ========== */
int main(void)
{
    GPIO_Config();

    while (1)
    {
        /* 检测 K1 按下（高电平） */
        if (KEY1_DOWN())
        {
            delay_ms(20);            /* 按键消抖 */
            if (KEY1_DOWN())
            {
                Beep_ThreeTimes();   /* 三响一停 */

                /* 等待按键松开，避免长按重复触发 */
                while (KEY1_DOWN())
                {
                    /* 空等 */
                }
                delay_ms(20);        /* 松手消抖 */
            }
        }
    }
}
