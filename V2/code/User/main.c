#include "debug.h"

/* Pinout */
#define ROW1_PIN GPIO_Pin_1 /* PC1 */
#define ROW2_PIN GPIO_Pin_2 /* PC2 */
#define ROW3_PIN GPIO_Pin_3 /* PC3 */
#define COL1_PIN GPIO_Pin_4 /* PC4 */
#define COL2_PIN GPIO_Pin_6 /* PC6 */
#define COL3_PIN GPIO_Pin_7 /* PC7 */
#define COL4_PIN GPIO_Pin_5 /* PD5 */
#define IR_PIN GPIO_Pin_4   /* PD4 */

/* NEC Keycodes */
#define NEC_POWER 0x20DF10EFUL
#define NEC_INPUT 0x20DFD02FUL
#define NEC_SETTINGS 0x20DFC23DUL
#define NEC_VOL_UP 0x20DF40BFUL
#define NEC_VOL_DOWN 0x20DFC03FUL
#define NEC_BACK 0x20DF14EBUL
#define NEC_UP 0x20DF02FDUL
#define NEC_DOWN 0x20DF827DUL
#define NEC_LEFT 0x20DFE01FUL
#define NEC_RIGHT 0x20DF609FUL
#define NEC_OK 0x20DF22DDUL

#define NEC_BITS 32

/* NEC Timing (us) */
#define NEC_HDR_MARK 9000
#define NEC_HDR_SPACE 4500
#define NEC_BIT_MARK 560
#define NEC_ZERO_SPACE 560
#define NEC_ONE_SPACE 1690
#define IR_HALF_PERIOD_US 13 /* ~38.46kHz carrier */

typedef struct {
    uint8_t row;
    uint8_t col;
    uint32_t nec_code;
} button_map_t;

/* Matrix button layout */
static const button_map_t buttons[11] = {
    {0, 0, NEC_POWER   },
    {0, 1, NEC_INPUT   },
    {0, 2, NEC_SETTINGS},
    {0, 3, NEC_VOL_UP  },
    {1, 0, NEC_VOL_DOWN},
    {1, 1, NEC_BACK    },
    {1, 2, NEC_UP      },
    {1, 3, NEC_DOWN    },
    {2, 0, NEC_LEFT    },
    {2, 1, NEC_RIGHT   },
    {2, 2, NEC_OK      },
};

static GPIO_TypeDef *const row_port[3] = {GPIOC, GPIOC, GPIOC};
static const uint16_t row_pin[3] = {ROW1_PIN, ROW2_PIN, ROW3_PIN};
static GPIO_TypeDef *const col_port[4] = {GPIOC, GPIOC, GPIOC, GPIOD};
static const uint16_t col_pin[4] = {COL1_PIN, COL2_PIN, COL3_PIN, COL4_PIN};

/* IR Carrier Tx */
static void ir_init (void) {
    GPIO_InitTypeDef GPIO_InitStructure = {0};
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_Out_PP;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_10MHz;
    GPIO_InitStructure.GPIO_Pin = IR_PIN;
    GPIO_Init (GPIOD, &GPIO_InitStructure);
    GPIO_ResetBits (GPIOD, IR_PIN);
}

static void ir_mark (uint32_t duration_us) {
    uint32_t cycles = duration_us / (IR_HALF_PERIOD_US * 2);
    for (uint32_t i = 0; i < cycles; i++) {
        GPIO_WriteBit (GPIOD, IR_PIN, Bit_SET);
        Delay_Us (IR_HALF_PERIOD_US);
        GPIO_WriteBit (GPIOD, IR_PIN, Bit_RESET);
        Delay_Us (IR_HALF_PERIOD_US);
    }
}

static void ir_space (uint32_t duration_us) {
    GPIO_WriteBit (GPIOD, IR_PIN, Bit_RESET);
    Delay_Us (duration_us);
}

/* Transmit 32-bit NEC protocol frame (MSB first) */
static void nec_transmit (uint32_t data, uint8_t nbits) {
    ir_mark (NEC_HDR_MARK);
    ir_space (NEC_HDR_SPACE);

    for (uint32_t mask = 1UL << (nbits - 1); mask; mask >>= 1) {
        ir_mark (NEC_BIT_MARK);
        ir_space ((data & mask) ? NEC_ONE_SPACE : NEC_ZERO_SPACE);
    }

    /* Stop bit */
    ir_mark (NEC_BIT_MARK);
    GPIO_WriteBit (GPIOD, IR_PIN, Bit_RESET);
}

/* Keypad Matrix Scan Init */
static void matrix_init_scan_mode (void) {
    GPIO_InitTypeDef GPIO_InitStructure = {0};

    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IPD;
    GPIO_InitStructure.GPIO_Pin = ROW1_PIN | ROW2_PIN | ROW3_PIN;
    GPIO_Init (GPIOC, &GPIO_InitStructure);

    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_Out_PP;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_10MHz;
    GPIO_InitStructure.GPIO_Pin = COL1_PIN | COL2_PIN | COL3_PIN;
    GPIO_Init (GPIOC, &GPIO_InitStructure);
    GPIO_ResetBits (GPIOC, COL1_PIN | COL2_PIN | COL3_PIN);

    GPIO_InitStructure.GPIO_Pin = COL4_PIN;
    GPIO_Init (GPIOD, &GPIO_InitStructure);
    GPIO_ResetBits (GPIOD, COL4_PIN);
}

/* Returns button index (0..10), or -1 if invalid / ghosting */
static int matrix_scan_button (void) {
    int found = -1;
    int hits = 0;

    for (int c = 0; c < 4; c++) {
        GPIO_SetBits (col_port[c], col_pin[c]);
        Delay_Us (20);

        for (int r = 0; r < 3; r++) {
            if (GPIO_ReadInputDataBit (row_port[r], row_pin[r]) == Bit_SET) {
                for (int i = 0; i < 11; i++) {
                    if (buttons[i].row == r && buttons[i].col == c) {
                        found = i;
                        hits++;
                    }
                }
            }
        }

        GPIO_ResetBits (col_port[c], col_pin[c]);
    }

    return (hits == 1) ? found : -1;
}

/* Returns active key press count */
static int matrix_scan_any (void) {
    int hits = 0;
    for (int c = 0; c < 4; c++) {
        GPIO_SetBits (col_port[c], col_pin[c]);
        Delay_Us (20);
        for (int r = 0; r < 3; r++) {
            if (GPIO_ReadInputDataBit (row_port[r], row_pin[r]) == Bit_SET) {
                hits++;
            }
        }
        GPIO_ResetBits (col_port[c], col_pin[c]);
    }
    return hits;
}

/* Returns debounced button index, or -1 if invalid */
static int debounced_button (void) {
    Delay_Ms (5);
    int a = matrix_scan_button();
    if (a < 0)
        return -1;
    Delay_Ms (5);
    int b = matrix_scan_button();
    return (a == b) ? a : -1;
}

/* GPIO configuration for Standby mode */
static void gpio_idle_for_standby (void) {
    GPIO_InitTypeDef GPIO_InitStructure = {0};

    /* ROW: Floating input */
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IN_FLOATING;
    GPIO_InitStructure.GPIO_Pin = ROW1_PIN | ROW2_PIN | ROW3_PIN;
    GPIO_Init (GPIOC, &GPIO_InitStructure);

    /* COL: Pull-up input */
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IPU;
    GPIO_InitStructure.GPIO_Pin = COL1_PIN | COL2_PIN | COL3_PIN;
    GPIO_Init (GPIOC, &GPIO_InitStructure);
    GPIO_InitStructure.GPIO_Pin = COL4_PIN;
    GPIO_Init (GPIOD, &GPIO_InitStructure);

    /* IR pin: Output LOW */
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_Out_PP;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_10MHz;
    GPIO_InitStructure.GPIO_Pin = IR_PIN;
    GPIO_Init (GPIOD, &GPIO_InitStructure);
    GPIO_ResetBits (GPIOD, IR_PIN);
}

/* PA1 EXTI Wakeup init */
static void exti_pa1_wake_init (void) {
    EXTI_InitTypeDef EXTI_InitStructure = {0};
    NVIC_InitTypeDef NVIC_InitStructure = {0};
    GPIO_InitTypeDef GPIO_InitStructure = {0};

    RCC_APB2PeriphClockCmd (RCC_APB2Periph_AFIO, ENABLE);

    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IN_FLOATING;
    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_1;
    GPIO_Init (GPIOA, &GPIO_InitStructure);

    GPIO_EXTILineConfig (GPIO_PortSourceGPIOA, GPIO_PinSource1);

    EXTI_InitStructure.EXTI_Line = EXTI_Line1;
    EXTI_InitStructure.EXTI_Mode = EXTI_Mode_Interrupt;
    EXTI_InitStructure.EXTI_Trigger = EXTI_Trigger_Rising;
    EXTI_InitStructure.EXTI_LineCmd = ENABLE;
    EXTI_Init (&EXTI_InitStructure);

    NVIC_InitStructure.NVIC_IRQChannel = EXTI7_0_IRQn;
    NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 1;
    NVIC_InitStructure.NVIC_IRQChannelSubPriority = 1;
    NVIC_InitStructure.NVIC_IRQChannelCmd = ENABLE;
    NVIC_Init (&NVIC_InitStructure);
}

void EXTI7_0_IRQHandler (void) __attribute__ ((interrupt ("WCH-Interrupt-fast")));

void EXTI7_0_IRQHandler (void) {
    if (EXTI_GetITStatus (EXTI_Line1) != RESET) {
        EXTI_ClearITPendingBit (EXTI_Line1);
    }
}

/* Wait until all buttons are released */
static void wait_all_released (void) {
    uint32_t timeout = 0;
    while (matrix_scan_any() > 0) {
        Delay_Ms (10);
        if (++timeout > 300)
            break;
    }
}

int main (void) {
    NVIC_PriorityGroupConfig (NVIC_PriorityGroup_1);
    SystemCoreClockUpdate();
    Delay_Init();

    RCC_APB2PeriphClockCmd (RCC_APB2Periph_GPIOA | RCC_APB2Periph_GPIOC |
                                RCC_APB2Periph_GPIOD | RCC_APB2Periph_AFIO,
                            ENABLE);

    ir_init();
    exti_pa1_wake_init();
    gpio_idle_for_standby();

    for (;;) {
        PWR_EnterSTANDBYMode (PWR_STANDBYEntry_WFE);

        /* Re-init clock & delay timers after Standby wakeup */
        SystemCoreClockUpdate();
        Delay_Init();

        matrix_init_scan_mode();

        int idx = debounced_button();
        if (idx >= 0) {
            nec_transmit (buttons[idx].nec_code, NEC_BITS);
            wait_all_released();
        }

        gpio_idle_for_standby();
        Delay_Ms (20);
    }
}