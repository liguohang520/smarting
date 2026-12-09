/**
  ******************************************************************************
  * @file    led.c
  * @brief   野火"指南者"开发板：K1 控制 RGB 七色循环亮/灭；K2 触发蜂鸣器三短三长
  *
  * 硬件连接（依据《野火_指南者原理图_2020-05-06.pdf》）：
  *   RGB LED 共阳接法：公共端接 3V3，三个阴极经限流电阻接 GPIO，
  *   因此 **低电平点亮、高电平熄灭**。
  *     LED_R（红） -> PB0
  *     LED_G（绿） -> PB1
  *     LED_B（蓝） -> PB5
  *   按键 K1(KEY1) -> PA0，按下为高电平（外部 4.7K 下拉到 GND）。
  *   按键 K2(KEY2) -> PC13，按下为高电平（外部 4.7K 下拉到 GND）。
  *   蜂鸣器 BEEP   -> PA8，经 1K 电阻驱动 NPN 三极管，**高电平响**。
  *
  * 功能：
  *   按 K1   -> 启动/停止七色循环（红→绿→蓝→品红→黄→青→白，各 1 秒）；
  *   按 K2   -> 蜂鸣器响三短三长（滴滴滴——嘟嘟嘟），响完自动停止，仅一次；
  *   长按不重复触发。蜂鸣器与 LED 可同时工作。
  *
  * 说明：本程序 **不使用任何硬件定时器**（无 TIM、无 SysTick），
  *       仅用 GPIO 读写 + 软件空循环做延时、消抖和蜂鸣器节奏控制。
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

#define KEY1_PORT    GPIOA
#define KEY1_PIN     GPIO_Pin_0
#define KEY1_CLK     RCC_APB2Periph_GPIOA
#define KEY1_DOWN()  (GPIO_ReadInputDataBit(KEY1_PORT, KEY1_PIN) == Bit_SET)

#define KEY2_PORT    GPIOC
#define KEY2_PIN     GPIO_Pin_13
#define KEY2_CLK     RCC_APB2Periph_GPIOC
#define KEY2_DOWN()  (GPIO_ReadInputDataBit(KEY2_PORT, KEY2_PIN) == Bit_SET)

#define BEEP_PORT    GPIOA
#define BEEP_PIN     GPIO_Pin_8
#define BEEP_CLK     RCC_APB2Periph_GPIOA
/* 共射 NPN 驱动：PA8 高电平 -> 蜂鸣器响 */
#define BEEP_ON()    GPIO_SetBits(BEEP_PORT, BEEP_PIN)
#define BEEP_OFF()   GPIO_ResetBits(BEEP_PORT, BEEP_PIN)

/* 共阳：低电平亮，高电平灭 */
#define LED_R(on)    do { if (on) GPIO_ResetBits(LED_R_PORT, LED_R_PIN); \
                          else     GPIO_SetBits(LED_R_PORT, LED_R_PIN); } while (0)
#define LED_G(on)    do { if (on) GPIO_ResetBits(LED_G_PORT, LED_G_PIN); \
                          else     GPIO_SetBits(LED_G_PORT, LED_G_PIN); } while (0)
#define LED_B(on)    do { if (on) GPIO_ResetBits(LED_B_PORT, LED_B_PIN); \
                          else     GPIO_SetBits(LED_B_PORT, LED_B_PIN); } while (0)

/* 每种颜色保持时间（约毫秒） */
#define COLOR_DELAY_MS   1000

/* 蜂鸣器节奏（约毫秒）：三短 + 三长 */
#define BEEP_DOT_MS      150
#define BEEP_DASH_MS     450
#define BEEP_GAP_MS      150
#define BEEP_PATTERN_LEN 6

/* ========== 软件毫秒延时（非定时器，volatile 防止被优化掉） ========== */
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
static void GPIO_Config(void)
{
    GPIO_InitTypeDef gpio;

    /* RGB LED 引脚：推挽输出，初始全灭（输出高电平） */
    RCC_APB2PeriphClockCmd(LED_CLK, ENABLE);
    gpio.GPIO_Pin   = LED_R_PIN | LED_G_PIN | LED_B_PIN;
    gpio.GPIO_Mode  = GPIO_Mode_Out_PP;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOB, &gpio);
    GPIO_SetBits(GPIOB, LED_R_PIN | LED_G_PIN | LED_B_PIN);

    /* K1 / K2 引脚：浮空输入（外部 4.7K 已下拉到 GND） */
    RCC_APB2PeriphClockCmd(KEY1_CLK | KEY2_CLK, ENABLE);
    gpio.GPIO_Pin  = KEY1_PIN;
    gpio.GPIO_Mode = GPIO_Mode_IN_FLOATING;
    GPIO_Init(KEY1_PORT, &gpio);
    gpio.GPIO_Pin  = KEY2_PIN;
    GPIO_Init(KEY2_PORT, &gpio);

    /* 蜂鸣器引脚：推挽输出，初始关闭（输出低电平） */
    RCC_APB2PeriphClockCmd(BEEP_CLK, ENABLE);
    gpio.GPIO_Pin   = BEEP_PIN;
    gpio.GPIO_Mode  = GPIO_Mode_Out_PP;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(BEEP_PORT, &gpio);
    BEEP_OFF();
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

/* ========== 蜂鸣器：三短三长序列（前 3 短、后 3 长） ========== */
static const uint16_t BeepPattern[BEEP_PATTERN_LEN] =
{
    BEEP_DOT_MS,  BEEP_DOT_MS,  BEEP_DOT_MS,   /* 三短 */
    BEEP_DASH_MS, BEEP_DASH_MS, BEEP_DASH_MS   /* 三长 */
};

static uint8_t  beep_active    = 0;   /* 序列进行中标志 */
static uint8_t  beep_idx       = 0;   /* 当前第几个音 0~5 */
static uint8_t  beep_phase_on  = 0;   /* 1=正在响，0=静音间隔 */
static uint16_t beep_remain    = 0;   /* 当前阶段剩余时间（ms） */

/* 启动一次三短三长（按 K2 调用） */
static void Beep_Start(void)
{
    beep_active   = 1;
    beep_idx      = 0;
    beep_phase_on = 1;
    beep_remain   = BeepPattern[0];
    BEEP_ON();
}

/* 每 1ms 推进一次蜂鸣器状态机；响完自动停止，仅一次 */
static void Beep_Tick(void)
{
    if (!beep_active)
    {
        return;
    }

    if (beep_remain > 0)
    {
        beep_remain--;
        return;
    }

    if (beep_phase_on)
    {
        /* 一个音结束 -> 进入静音间隔 */
        BEEP_OFF();
        beep_phase_on = 0;
        beep_remain   = BEEP_GAP_MS;
    }
    else
    {
        /* 间隔结束 -> 下一个音，或序列结束 */
        beep_idx++;
        if (beep_idx >= BEEP_PATTERN_LEN)
        {
            beep_active = 0;
            BEEP_OFF();
        }
        else
        {
            beep_phase_on = 1;
            beep_remain   = BeepPattern[beep_idx];
            BEEP_ON();
        }
    }
}

/* ========== 主函数 ========== */
int main(void)
{
    uint8_t  running   = 0;     /* 七色循环运行状态：0=停止/灭，1=运行 */
    uint8_t  key1_last = 0;     /* K1 上次状态，用于边沿检测 */
    uint8_t  key2_last = 0;     /* K2 上次状态，用于边沿检测 */
    uint8_t  color_idx = 0;     /* 当前颜色索引 0~6 */
    uint16_t t;

    GPIO_Config();

    while (1)
    {
        /* ---- 检测 K1 上升沿：切换七色循环开/关 ---- */
        if (KEY1_DOWN() && !key1_last)
        {
            delay_ms(20);              /* 软件消抖 */
            if (KEY1_DOWN())
            {
                running = !running;    /* 翻转运行状态 */

                if (running)
                {
                    color_idx = 0;     /* 从头开始七色循环 */
                }
                else
                {
                    LED_SetColor(0, 0, 0);   /* 停止：熄灭 */
                }

                /* 等待松手，避免长按期间重复触发 */
                while (KEY1_DOWN())
                {
                    delay_ms(1);
                    Beep_Tick();
                }
                delay_ms(20);          /* 松手消抖 */
            }
        }
        key1_last = KEY1_DOWN();

        /* ---- 检测 K2 上升沿：蜂鸣器三短三长，仅一次 ---- */
        if (KEY2_DOWN() && !key2_last)
        {
            delay_ms(20);
            if (KEY2_DOWN())
            {
                Beep_Start();          /* 启动序列，响完自动停 */

                /* 等待松手，期间继续推进蜂鸣器状态机 */
                while (KEY2_DOWN())
                {
                    delay_ms(1);
                    Beep_Tick();
                }
                delay_ms(20);
            }
        }
        key2_last = KEY2_DOWN();

        /* ---- 运行时：七色循环；熄灭时：短空等。两种情况下都推进蜂鸣器 ---- */
        if (running)
        {
            LED_SetColor(ColorTable[color_idx][0],
                         ColorTable[color_idx][1],
                         ColorTable[color_idx][2]);

            /* 分段延时：每 1ms 检查一次按键，保证按 K1/K2 能及时响应 */
            for (t = 0; t < COLOR_DELAY_MS; t++)
            {
                delay_ms(1);
                Beep_Tick();
                if ((KEY1_DOWN() && !key1_last) || (KEY2_DOWN() && !key2_last))
                {
                    break;             /* 检测到新按下，跳出让下一轮处理 */
                }
                key1_last = KEY1_DOWN();
                key2_last = KEY2_DOWN();
            }

            color_idx = (color_idx + 1) % 7;   /* 下一个颜色 */
        }
        else
        {
            for (t = 0; t < 5; t++)
            {
                delay_ms(1);
                Beep_Tick();
            }
        }
    }
}
