/* K1 -> Buzzer SOS signal for 8051 / Keil C51
 * Default: 3 short beeps + 3 long beeps
 * Set SOS_FULL to 1 for standard SOS: 3 short + 3 long + 3 short
 */

#include <REG52.H>

/* ---- Hardware mapping: change these two lines for your board ---- */
sbit K1   = P3^2;   /* K1 key input */
sbit BEEP = P2^0;   /* buzzer control pin */

/* ---- Active levels: common connection = key pressed low, buzzer on low ---- */
#define KEY_PRESSED  0
#define KEY_RELEASED 1
#define BEEP_ON      0
#define BEEP_OFF     1

/* 0 = 3 short + 3 long (as requested); 1 = full standard SOS */
#define SOS_FULL     0

/* Morse timing: dot = 150 ms, dash = 450 ms, symbol gap = 150 ms */
#define DOT_MS        150
#define DASH_MS       450
#define GAP_MS        150
#define GROUP_GAP_MS  450

/* Key sensitivity: shorter debounce = more responsive (5 ms) */
#define DEBOUNCE_MS   5

/* Approximate 1 ms delay for classic 12 MHz / 12T 8051 */
void delay_ms(unsigned int ms)
{
    unsigned int i, j;
    for (i = ms; i > 0; i--)
        for (j = 115; j > 0; j--);
}

/* One beep: turn buzzer on for on_ms, then off for GAP_MS */
void tone(unsigned int on_ms)
{
    BEEP = BEEP_ON;
    delay_ms(on_ms);
    BEEP = BEEP_OFF;
    delay_ms(GAP_MS);
}

void play_sos(void)
{
    unsigned char i;

    /* 3 short */
    for (i = 0; i < 3; i++)
        tone(DOT_MS);

    /* extra pause between groups (tone() already added GAP_MS) */
    delay_ms(GROUP_GAP_MS - GAP_MS);

    /* 3 long */
    for (i = 0; i < 3; i++)
        tone(DASH_MS);

#if SOS_FULL
    delay_ms(GROUP_GAP_MS - GAP_MS);
    for (i = 0; i < 3; i++)
        tone(DOT_MS);
#endif
}

void main(void)
{
    bit last_key = KEY_RELEASED;   /* previous key state for edge detection */

    BEEP = BEEP_OFF;

    while (1)
    {
        if (K1 == KEY_PRESSED && last_key == KEY_RELEASED)
        {
            delay_ms(DEBOUNCE_MS); /* short debounce, faster response */
            if (K1 == KEY_PRESSED)
            {
                last_key = KEY_PRESSED;
                play_sos();        /* trigger immediately on press, no wait for release */
            }
        }
        else if (K1 == KEY_RELEASED)
        {
            last_key = KEY_RELEASED;
        }
    }
}
