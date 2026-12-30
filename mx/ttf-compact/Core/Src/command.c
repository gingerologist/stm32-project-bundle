/*
 * command.c
 *
 *  Created on: Apr 23, 2024
 *      Author: matianfu@gingerologist.com
 */
/* Includes ------------------------------------------------------------------*/

#define TTF_COMPACT_MOD

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "FreeRTOS.h"
#include "queue.h"

#include "cmsis_os.h"

#include "main.h"
#include "profile.h"

#include "edge_detect.h"

#define EMBEDDED_CLI_IMPL
#include "embedded_cli.h"

/**
 * SOMEDAY https://github.com/MaJerle/stm32-usart-uart-dma-rx-tx
 * https://deepbluembedded.com/how-to-receive-uart-serial-data-with-stm32-dma-interrupt-polling/
 */

/* Private includes ----------------------------------------------------------*/
/* Private typedef -----------------------------------------------------------*/

/* Private define ------------------------------------------------------------*/
/* Private macro -------------------------------------------------------------*/

/* Private variables ---------------------------------------------------------*/

EmbeddedCliConfig *cli_config = NULL;
EmbeddedCli *cli = NULL;

/* Private function prototypes -----------------------------------------------*/
static void cli_writeChar(EmbeddedCli *embeddedCli, char c);
static void CLI_CMD_List(EmbeddedCli *cli, char *args, void *context);
static void CLI_CMD_Define(EmbeddedCli *cli, char *args, void *context);

/* Private user code ---------------------------------------------------------*/
static void cli_writeChar(EmbeddedCli *embeddedCli, char c) {
  uint8_t chr = c;
  HAL_UART_Transmit(&CONSOLE_UART, &chr, 1, HAL_MAX_DELAY);
}

static void CLI_CMD_List(EmbeddedCli *cli, char *args, void *context) {
  for (int i = 0; i < 16; i++) {
    print_profile(i);
  }
}

/**
 *
 */
CliCommandBinding cli_cmd_list_binding = {"list", "Print profile 0 to 15",
                                          false, NULL, CLI_CMD_List};

/**
 * @brief  Parses a string containing a number from "0" to "15" and converts it
 * to an integer index.
 * @param  str: Pointer to the input string to be parsed
 * @param  index: Pointer to store the resulting integer index (0-15)
 * @retval true if parsing was successful (input was "0" to "15"), false
 * otherwise
 */
static bool parse_profile_index(const char *str, int *index) {
  size_t len = strlen(str);
  if (len == 1 && str[0] >= '0' && str[0] <= '9') {
    *index = str[0] - '0'; // Convert '0'-'9' to 0-9
    return true;
  }
  if (len == 2 && str[0] == '1' && str[1] >= '0' && str[1] <= '5') {
    *index = 10 + (str[1] - '0'); // Convert "10"-"15" to 10-15
    return true;
  }
  return false;
}

/**
 * @brief  Parses a single character string to determine the phase index.
 * @param  str: Pointer to the input string to be parsed
 * @param  phase: Pointer to store the resulting phase index (0 for 'a', 1 for
 * 'b')
 * @retval true if parsing was successful (input was 'a' or 'b'), false
 * otherwise
 */
static bool parse_phase_index(const char *str, int *phase) {
  size_t len = strlen(str);

  if (len > 1) {
    return false;
  }

  if (str[0] == 'a') {
    *phase = 0;
    return true;
  }

  if (str[0] == 'b') {
    *phase = 1;
    return true;
  }

  return false;
}

/**
 * convert string format (nnnn,nnnn,nnnn,nnnn)
 * to binary format (union of uint32_t, bits, and char[])
 *
 * return true if success
 */
static bool parse_phase_padscfg_v2(const char *str, allpads_v2_t *padscfg) {
  size_t len = strlen(str);
  if (len != 19)
    return false;

  for (int i = 0; i < 19; i++) {
    if (i == 4 || i == 9 || i == 14) {
      if (str[i] != ',')
        return false;
    } else if (str[i] != '0' && str[i] != '1' && str[i] != '2') {
      return false;
    }

    unsigned int val = str[i] - '0';
    switch (i) {
    case 0:
      padscfg->a1 = val;
      break;
    case 1:
      padscfg->a2 = val;
      break;
    case 2:
      padscfg->a3 = val;
      break;
    case 3:
      padscfg->a4 = val;
      break;
    case 5:
      padscfg->b1 = val;
      break;
    case 6:
      padscfg->b2 = val;
      break;
    case 7:
      padscfg->b3 = val;
      break;
    case 8:
      padscfg->b4 = val;
      break;
    case 10:
      padscfg->c1 = val;
      break;
    case 11:
      padscfg->c2 = val;
      break;
    case 12:
      padscfg->c3 = val;
      break;
    case 13:
      padscfg->c4 = val;
      break;
    case 15:
      padscfg->d1 = val;
      break;
    case 16:
      padscfg->d2 = val;
      break;
    case 17:
      padscfg->d3 = val;
      break;
    case 18:
      padscfg->d4 = val;
      break;
    default:
      break;
    }
  }

  return true;
}

/**
 * @brief  Parses a string to extract a phase duration value.
 * @param  p: Pointer to the input string to be parsed
 * @param  duration: Pointer to store the resulting duration value
 * @retval true if parsing was successful, false otherwise
 *
 * @note   The function validates that:
 *         - Input pointers are not NULL
 *         - Input string contains only a valid integer
 *         - The value is within the allowed range (0-3600)
 */
static bool parse_phase_duration(const char *p, int *duration) {
  char *endptr;
  long value;

  // Check for null pointer
  if (p == NULL || duration == NULL)
    return false;

  // Convert string to long integer
  value = strtol(p, &endptr, 10);

  // Check that the entire string was consumed (valid number only)
  if (*endptr != '\0')
    return false;

  // Check range
  if (value < 0 || value > 3600)
    return false;

  *duration = (int)value;
  return true;
}

/**
 * @brief  Parses a string to extract a phase level value.
 * @param  p: Pointer to the input string to be parsed
 * @param  level: Pointer to store the resulting level value
 * @retval true if parsing was successful, false otherwise
 *
 * @note   The function validates that:
 *         - Input pointers are not NULL
 *         - Input string contains only a valid integer
 *         - The value is within the allowed range (0-100)
 */
static bool parse_phase_level(const char *p, int *level) {
  char *endptr;
  long value;

  // Check for null pointer
  if (p == NULL || level == NULL)
    return false;

  // Convert string to long integer
  value = strtol(p, &endptr, 10);

  // Check that the entire string was consumed (valid number only)
  if (*endptr != '\0')
    return false;

  // Check range
  if (value < 0 || value > 100)
    return false;

  *level = (int)value;
  return true;
}

static bool parse_phase_freq(const char *p, uint32_t *freq) {
  char *endptr;
  long value;

  // Check for null pointer
  if (p == NULL || freq == NULL)
    return false;

  // Convert string to long integer
  value = strtol(p, &endptr, 10);

  // Check that the entire string was consumed (valid number only)
  if (*endptr != '\0')
    return false;

  *freq = (int)value;
  return true;
}

/*
 * example:
 *  define 1 a 11111,11111,11111;22222,22222,22222;00000,00000,00000 33 100
 *
 *  where 1     0-15 [1-based index]
 *        a     a or b
 *        11111,11111,11111;22222,22222,22222;00000,00000,00000
 *        33    duration in seconds
 *        100   voltage level
 */

/**
 * example:
 *   define 1 a 1111,0000,2222,0000 33 100
 */
static void CLI_CMD_Define(EmbeddedCli *cli, char *args, void *context) {
  const char *p;
  int profile_index;
  int phase_index;
  phase_v2_t phase;

  uint16_t count = embeddedCliGetTokenCount(args);

  if (count != 6) {
    printf("error: define command requires exact 5 arguments.\r\n");
    return;
  }

  p = embeddedCliGetToken(args, 1);
  if (!parse_profile_index(p, &profile_index)) {
    printf("error: invalid profile index.\r\n");
    return;
  }

  p = embeddedCliGetToken(args, 2);
  if (!parse_phase_index(p, &phase_index)) {
    printf("error: invalid profile phase.\r\n");
    return;
  }

  p = embeddedCliGetToken(args, 3);
  if (!parse_phase_padscfg_v2(p, &phase.pads)) {
    printf("error: invalid pads config.\r\n");
    return;
  }

  p = embeddedCliGetToken(args, 4);
  if (!parse_phase_duration(p, &phase.duration)) {
    printf("error: invalid phase duration.\r\n");
    return;
  }

  p = embeddedCliGetToken(args, 5);
  if (!parse_phase_level(p, &phase.level)) {
    printf("error: invalid phase level.\r\n");
    return;
  }

  p = embeddedCliGetToken(args, 6);
  if (!parse_phase_freq(p, &phase.freq)) {
    printf("error: invalid phase frequency.\r\n");
    return;
  }

  // Check range
  if (phase.freq < 50000 || phase.freq > 500000) {
    printf("error: invalid frequency range (50000 to 500000).\r\n");
    return;
  }

  set_profile_phase(profile_index, phase_index, &phase);

  print_profile(profile_index);
}

CliCommandBinding cli_cmd_define_binding = {
    "define",
    "Define a profile. Example:\r\n"
    "        # define profile 0, phase a, with 30 seconds, 100% voltage, and "
    "5000 Hz\r\n\r\n"
    "        > define 0 a 1111,0000,2222,0000 30 100 5000\r\n\r\n"
    "        # define profile 15, phase b, with 3600 seconds, 10% voltage, and "
    "500 KHz\r\n\r\n"
    "        > define 15 b 1111,0000,2222,0000 3600 10 500000\r\n\r\n",
    true, NULL, CLI_CMD_Define};

// static void CLI_CMD_Save(EmbeddedCli *cli, char *args, void *context) {}

static void CLI_CMD_Clear(EmbeddedCli *cli, char *args, void *context) {
  // printf("\033[2J\033[H"); This does not work
  // printf("\x1B[2J\x1B[H"); This does not work either
  HAL_UART_Transmit(&CONSOLE_UART, (uint8_t *)"\x1B[2J\x1B[H", 7,
                    100); // this works :)
}

CliCommandBinding cli_cmd_clear_binding = {"clear", "Clear the screen.", false,
                                           NULL, CLI_CMD_Clear};

static void CLI_CMD_Reboot(EmbeddedCli *cli, char *args, void *context) {
  NVIC_SystemReset();
}

CliCommandBinding cli_cmd_reboot_binding = {"reboot", "Reboot the processor.",
                                            false, NULL, CLI_CMD_Reboot};

/*
 * Active Low (There is an ON label on switch)
 */
static void CLI_CMD_Dip(EmbeddedCli *cli, char *args, void *context) {
  printf(
      "SW1: %s, SW2: %s, SW3: %s, SW4: %s, SW5: %s%s",
      (HAL_GPIO_ReadPin(SW1_GPIO_Port, SW1_Pin) == GPIO_PIN_SET) ? "off" : "on",
      (HAL_GPIO_ReadPin(SW2_GPIO_Port, SW2_Pin) == GPIO_PIN_SET) ? "off" : "on",
      (HAL_GPIO_ReadPin(SW3_GPIO_Port, SW3_Pin) == GPIO_PIN_SET) ? "off" : "on",
      (HAL_GPIO_ReadPin(SW4_GPIO_Port, SW4_Pin) == GPIO_PIN_SET) ? "off" : "on",
      (HAL_GPIO_ReadPin(SW5_GPIO_Port, SW5_Pin) == GPIO_PIN_SET) ? "off" : "on",
      "\r\n");
}

CliCommandBinding cli_cmd_dip_binding = {
    "dip", "Show on board DIP switch states.", false, NULL, CLI_CMD_Dip};

static void CLI_CMD_LED(EmbeddedCli *cli, char *args, void *context) {
  HAL_GPIO_TogglePin(LEDC_GPIO_Port, LEDC_Pin);
  vTaskDelay(500);
  HAL_GPIO_TogglePin(LEDC_GPIO_Port, LEDC_Pin);
  vTaskDelay(500);
  HAL_GPIO_TogglePin(LEDC_GPIO_Port, LEDC_Pin);
  vTaskDelay(500);
  HAL_GPIO_TogglePin(LEDC_GPIO_Port, LEDC_Pin);
  vTaskDelay(500);
  HAL_GPIO_TogglePin(LEDC_GPIO_Port, LEDC_Pin);
  vTaskDelay(500);
  HAL_GPIO_TogglePin(LEDC_GPIO_Port, LEDC_Pin);
  vTaskDelay(500);
}

CliCommandBinding cli_cmd_led_binding = {
    "led", "blink led (for testing purposes).", false, NULL, CLI_CMD_LED};

static void CLI_CMD_LL(EmbeddedCli *cli, char *args, void *context) {
  printf("DDBF profile:\r\n");
  print_profile(DDBF_PROFILE_INDEX);
  printf("CURR profile:\r\n");
  print_profile(CURR_PROFILE_INDEX);
  printf("NEXT profile:\r\n");
  print_profile(NEXT_PROFILE_INDEX);
}

CliCommandBinding cli_cmd_ll_binding = {
    "ll", "Print internal profiles (for testing purposes only)", false, NULL,
    CLI_CMD_LL};

extern UART_HandleTypeDef huart6;

static void CLI_CMD_FF(EmbeddedCli *cli, char *args, void *context) {
  uint16_t count = embeddedCliGetTokenCount(args);
  allpads_v2_t pads;

  if (count != 1) {
    printf("error: ff requires exactly 1 argument.\r\n");
    return;
  }

  const char *p = embeddedCliGetToken(args, 1);
  if (strlen(p) == 1 && p[0] == '0') {
    UART_Send(0);
  } else if (strlen(p) == 19) {
    if (parse_phase_padscfg_v2(p, &pads)) {

      UART_Send(pads.word);
    } else {
      printf("error: failed to parse: %s\r\n", p);
      return;
    }
  } else {
    printf("error: len: %d\r\n", strlen(p));
    return;
  }

  //  // drain
  //  // UART_FLAG_TC - tx complete
  //  // UART_FLAG_RXNE - rx not empty
  //  while (!__HAL_UART_GET_FLAG(&huart6, UART_FLAG_TC))
  //    ;
  //  while (!__HAL_UART_GET_FLAG(&huart6, UART_FLAG_RXNE))
  //    ;
  //  (void)huart6.Instance->DR;
  //
  //  // clear all error flag
  //  // ORE - overron error
  //  // NE  - noise error
  //  // FE  - frame error, incompatible frame format such as baudrate, stopbit
  //  etc.
  //  // PE  - parity error
  //  __HAL_UART_CLEAR_FLAG(&huart6, UART_FLAG_ORE | UART_FLAG_NE | UART_FLAG_FE
  //  |
  //                                     UART_FLAG_PE);
}

CliCommandBinding cli_cmd_ff_binding = {
    "ff",
    "forward a pad conf to board b. eg:\r\n"
    "          ff 0000,1111,0000,2222\r\n"
    "          ff 0       # equivalent to 0000,0000,0000,0000\r\n",
    true, NULL, CLI_CMD_FF};

void StartUxTask(void const *argument) {

#ifndef TTF_COMPACT_MOD
  static SW_HandleTypeDef sw5_handle = {
      .status = SW_RELEASED,
      .count = 0,
      .max_count = 3 // Default debounce
  };
#else
  static SW_HandleTypeDef sw999_handle = {
      .status = SW_RELEASED,
      .count = 0,
      .max_count = 3 // Default debounce
  };
#endif

  /* USER CODE BEGIN 5 */
  cli_config = embeddedCliDefaultConfig();
  cli_config->maxBindingCount = 16;
  cli = embeddedCliNew(cli_config);
  cli->writeChar = cli_writeChar;

  embeddedCliAddBinding(cli, cli_cmd_list_binding);

  embeddedCliAddBinding(cli, cli_cmd_define_binding);
  embeddedCliAddBinding(cli, cli_cmd_clear_binding);
  embeddedCliAddBinding(cli, cli_cmd_reboot_binding);
  embeddedCliAddBinding(cli, cli_cmd_dip_binding);
  embeddedCliAddBinding(cli, cli_cmd_ll_binding);
  embeddedCliAddBinding(cli, cli_cmd_ff_binding);

  vTaskDelay(100);

  // generate the first prompt symbol
  embeddedCliReceiveChar(cli, 8);
  embeddedCliProcess(cli);

  /* Infinite loop */
  for (;;) {
    uint8_t c;
    HAL_StatusTypeDef status = HAL_UART_Receive(&CONSOLE_UART, &c, 1, 10);
    if (status == HAL_OK) {
      embeddedCliReceiveChar(cli, c);
      embeddedCliProcess(cli);
    }

    // All switches are actively low. That is, when switch to ON, a falling edge
    // is detected.
#ifndef TTF_COMPACT_MOD
    int edge =
        GPIO_EdgeDetect(&sw5_handle, HAL_GPIO_ReadPin(SW5_GPIO_Port, SW5_Pin));
#else
    int edge = GPIO_EdgeDetect(&sw999_handle,
                               HAL_GPIO_ReadPin(SW999_GPIO_Port, SW999_Pin));
#endif

    if (edge < 0) {
      unsigned int bits = 0;

      if (GPIO_PIN_RESET == HAL_GPIO_ReadPin(SW1_GPIO_Port, SW1_Pin)) {
        bits |= 1;
      }

      if (GPIO_PIN_RESET == HAL_GPIO_ReadPin(SW2_GPIO_Port, SW2_Pin)) {
        bits |= 2;
      }

      if (GPIO_PIN_RESET == HAL_GPIO_ReadPin(SW3_GPIO_Port, SW3_Pin)) {
        bits |= 4;
      }

      if (GPIO_PIN_RESET == HAL_GPIO_ReadPin(SW4_GPIO_Port, SW4_Pin)) {
        bits |= 8;
      }

#ifndef TTF_COMPACT_MOD
#else
//      if (GPIO_PIN_RESET == HAL_GPIO_ReadPin(SW5_GPIO_Port, SW5_Pin)) {
//        bits |= 16;
//      }
#endif

      printf("switch ON, do profile %d\r\n", bits);

      do_profile(bits);
      HAL_GPIO_WritePin(LEDC_GPIO_Port, LEDC_Pin, GPIO_PIN_SET);
    }

    if (edge > 0) {
      printf("switch OFF, do STOP profile\r\n");

      do_profile(STOP_PROFILE_INDEX);
      HAL_GPIO_WritePin(LEDC_GPIO_Port, LEDC_Pin, GPIO_PIN_RESET);
    }

    // wait 10ms
    vTaskDelay(10);
  }
  /* USER CODE END 5 */
}
