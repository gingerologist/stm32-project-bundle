/*
 * hv2801.c
 *
 *  Created on: Nov 4, 2025
 *      Author: matia
 */

/* HV2801 High Voltage Switch Controller for STM32F405
 * SPI1: PB3 (SCK), PB5 (MOSI)
 * Mode 3: CPOL=1, CPHA=2Edge
 * Software NSS control via GPIO
 */

#include "stm32f4xx_hal.h"
#include "cmsis_os.h"

#include "main.h"
#include "hv2801.h"

#define HI(x) HAL_GPIO_WritePin(x##_GPIO_Port, x##_Pin, GPIO_PIN_SET)
#define LO(x) HAL_GPIO_WritePin(x##_GPIO_Port, x##_Pin, GPIO_PIN_RESET)

#define NOP12()                                                                \
  __NOP();                                                                     \
  __NOP();                                                                     \
  __NOP();                                                                     \
  __NOP();                                                                     \
  __NOP();                                                                     \
  __NOP();                                                                     \
  __NOP();                                                                     \
  __NOP();                                                                     \
  __NOP();                                                                     \
  __NOP();                                                                     \
  __NOP();                                                                     \
  __NOP();

inline static void delay() {
  NOP12();
  NOP12();
  NOP12();
  NOP12();
  NOP12();
  NOP12();
}
/**
 * CLR (en), LEN (latch, nss-alike), CLK, DIN,
 * 1. init all high, delay
 * 2. len low
 * 3. delay
 * 4. clk low, data write
 * 5. delay
 * 6. clk high,
 * 7. delay, goto 4
 * 8. len high (latch)
 * 9. clr low (en)
 */
static void HV2801_LL_Write(uint32_t regval) {
  // all high and pulse CLR
  HI(MUX_LEN);
  HI(MUX_CLK);
  HI(MUX_DIN);
  HI(MUX_CLR);
  delay();
  LO(MUX_CLR);
  delay();

  // clock in data
  for (int i = 31; i >= 0; i--) {
    LO(MUX_CLK);
    if (regval & (1U << i)) { // MSB first
      HI(MUX_DIN);
    } else {
      LO(MUX_DIN);
    }
    delay();
    HI(MUX_CLK);
    delay();
  }

  // negative pulse LEN
  LO(MUX_LEN);
  delay();
  HI(MUX_LEN);
  delay();
}

/**
 * 这是ttf-ng-b板的定义
 */

/**
 * swN connects to
 *   com group (out B) if N is even (0..30)
 *   sig group (out A) if N is odd  (1..31)
 * sig and com has no meaning on differential output, they
 * are named this way for historical reasons, once the output
 * is single-ended.
 *
 * a1 -> Y2627
 * a2 -> Y3031
 * a3 -> Y2425
 * a4 -> Y2829
 *
 * b1 -> Y2021
 * b2 -> Y2223
 * b3 -> Y1819
 * b4 -> Y1617
 *
 * c1 -> Y1415
 * c2 -> Y1011
 * c3 -> Y1213
 * c4 -> Y 8 9
 *
 * d1 -> Y 4 5
 * d2 -> Y 0 1
 * d3 -> Y 6 7
 * d4 -> Y 2 3
 */
typedef union {
  uint32_t regval;
  struct {
#if 0
    /**
     * this is mapping on ttf-ng-b board
     */
    unsigned int d2 : 2;
    unsigned int d4 : 2;
    unsigned int d1 : 2;
    unsigned int d3 : 2;
    unsigned int c4 : 2;
    unsigned int c2 : 2;
    unsigned int c3 : 2;
    unsigned int c1 : 2;
    unsigned int b4 : 2;
    unsigned int b3 : 2;
    unsigned int b1 : 2;
    unsigned int b2 : 2;
    unsigned int a3 : 2;
    unsigned int a1 : 2;
    unsigned int a4 : 2;
    unsigned int a2 : 2;
#else
    /**
     * on ttf-compact board, no mapping is required.
     */
    unsigned int a1 : 2;
    unsigned int a2 : 2;
    unsigned int a3 : 2;
    unsigned int a4 : 2;
    unsigned int b1 : 2;
    unsigned int b2 : 2;
    unsigned int b3 : 2;
    unsigned int b4 : 2;
    unsigned int c1 : 2;
    unsigned int c2 : 2;
    unsigned int c3 : 2;
    unsigned int c4 : 2;
    unsigned int d1 : 2;
    unsigned int d2 : 2;
    unsigned int d3 : 2;
    unsigned int d4 : 2;
#endif
  };
} hv2801_reg_t;

#define MOD3(name) reg.name = pads.name % 3

void HV2801_Write(allpads_v2_t pads) {
  hv2801_reg_t reg = {.regval = 0};

  MOD3(a1);
  MOD3(a2);
  MOD3(a3);
  MOD3(a4);
  MOD3(b1);
  MOD3(b2);
  MOD3(b3);
  MOD3(b4);
  MOD3(c1);
  MOD3(c2);
  MOD3(c3);
  MOD3(c4);
  MOD3(d1);
  MOD3(d2);
  MOD3(d3);
  MOD3(d4);

  HV2801_LL_Write(reg.regval);
}
