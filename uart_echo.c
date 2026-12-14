/**
  ******************************************************************************
  * @file    uart_echo.c
  * @brief   Fire "Guide" STM32F103 board: USART1 debug echo
  *
  * Behavior:
  *   1. On power-on / RESET, the MCU sends a greeting message to the PC.
  *   2. After that, every byte the PC sends is echoed back unchanged.
  *      (classic serial echo, used to verify the TX/RX link)
  *
  * Hardware:
  *   USART1_TX -> PA9  (connect to USB-TTL RX)
  *   USART1_RX -> PA10 (connect to USB-TTL TX)
  *   Serial settings: 115200 baud, 8 data bits, no parity, 1 stop bit.
  *
  * Implementation notes:
  *   - Receive uses the USART1 RXNE interrupt, so no polling / no lost bytes.
  *   - Echo is done inside the ISR: read a byte, immediately send it back.
  *   - USART1_IRQHandler is defined here; if stm32f10x_it.c has an empty
  *     USART1_IRQHandler, delete it there to avoid a duplicate definition.
  ******************************************************************************
  */

#include "stm32f10x.h"

/* ========== serial config ========== */
#define DEBUG_USART        USART1
#define DEBUG_BAUD         115200

/* blocking send of a single byte (wait for transmit-data-register empty) */
static void USART_SendByte(uint8_t byte)
{
    while (USART_GetFlagStatus(DEBUG_USART, USART_FLAG_TXE) == RESET);
    USART_SendData(DEBUG_USART, byte);
}

/* blocking send of a NULL-terminated string */
static void USART_SendString(const char *s)
{
    while (*s)
    {
        USART_SendByte((uint8_t)*s++);
    }
}

/* ========== USART1 GPIO + peripheral + NVIC init ========== */
static void USART1_Config(void)
{
    GPIO_InitTypeDef gpio;
    USART_InitTypeDef usart;
    NVIC_InitTypeDef nvic;

    /* clocks: USART1 + GPIOA + AFIO */
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_USART1 | RCC_APB2Periph_GPIOA |
                           RCC_APB2Periph_AFIO, ENABLE);

    /* PA9 = USART1_TX, alternate-function push-pull */
    gpio.GPIO_Pin   = GPIO_Pin_9;
    gpio.GPIO_Mode  = GPIO_Mode_AF_PP;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOA, &gpio);

    /* PA10 = USART1_RX, floating input */
    gpio.GPIO_Pin  = GPIO_Pin_10;
    gpio.GPIO_Mode = GPIO_Mode_IN_FLOATING;
    GPIO_Init(GPIOA, &gpio);

    /* USART1: 115200 8N1, TX+RX, no flow control */
    usart.USART_BaudRate            = DEBUG_BAUD;
    usart.USART_WordLength          = USART_WordLength_8b;
    usart.USART_StopBits            = USART_StopBits_1;
    usart.USART_Parity              = USART_Parity_No;
    usart.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
    usart.USART_Mode                = USART_Mode_Tx | USART_Mode_Rx;
    USART_Init(DEBUG_USART, &usart);

    /* enable RXNE interrupt */
    USART_ITConfig(DEBUG_USART, USART_IT_RXNE, ENABLE);

    /* NVIC for USART1 */
    nvic.NVIC_IRQChannel                   = USART1_IRQn;
    nvic.NVIC_IRQChannelPreemptionPriority = 0x01;
    nvic.NVIC_IRQChannelSubPriority        = 0x01;
    nvic.NVIC_IRQChannelCmd                = ENABLE;
    NVIC_Init(&nvic);

    USART_Cmd(DEBUG_USART, ENABLE);
}

/* ========== USART1 receive interrupt: echo every byte back ========== */
void USART1_IRQHandler(void)
{
    if (USART_GetITStatus(DEBUG_USART, USART_IT_RXNE) != RESET)
    {
        uint16_t data = USART_ReceiveData(DEBUG_USART);
        USART_SendByte((uint8_t)data);   /* echo unchanged */
        USART_ClearITPendingBit(DEBUG_USART, USART_IT_RXNE);
    }
}

/* ========== main ========== */
int main(void)
{
    USART1_Config();

    /* Greeting sent once on power-on / RESET */
    USART_SendString("\r\n========================================\r\n");
    USART_SendString("  System RESET - USART1 Echo Ready\r\n");
    USART_SendString("  Baud 115200 8N1 | PA9=TX PA10=RX\r\n");
    USART_SendString("  Type anything, it will be echoed back.\r\n");
    USART_SendString("========================================\r\n\r\n");

    /* All work is interrupt-driven; sleep until a byte arrives. */
    while (1)
    {
        __WFI();
    }
}
