/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * File Name          : freertos.c
  * Description        : Code for freertos applications
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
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
#include "FreeRTOS.h"
#include "task.h"
#include "main.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */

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
/* USER CODE BEGIN Variables */

/* USER CODE END Variables */

/* Private function prototypes -----------------------------------------------*/
/* USER CODE BEGIN FunctionPrototypes */

/* USER CODE END FunctionPrototypes */

/* Private application code --------------------------------------------------*/
/* USER CODE BEGIN Application */

/* Everything below only runs once the system is already lost, which is why the
   port is driven by hand: the interrupts that normally carry the characters
   away are exactly what is not running any more. USART2 is left configured by
   the driver that owns it, so only its data register is touched here. */
static void PanicPutChar(char character)
{
  while ((USART2->SR & USART_SR_TXE) == 0)
  {
  }

  USART2->DR = (uint16_t)character;
}

static void PanicPutText(const char *text)
{
  while (*text != '\0')
  {
    PanicPutChar(*text);
    text++;
  }
}

static void PanicPutHex(unsigned long value)
{
  static const char digits[] = "0123456789ABCDEF";
  int shift;

  PanicPutText("0x");

  for (shift = 28; shift >= 0; shift -= 4)
    PanicPutChar(digits[(value >> shift) & 0x0FUL]);
}

void PanicHalt(const char *reason, const char *name, unsigned long value)
{
  taskDISABLE_INTERRUPTS();

  PanicPutText("\r\n" "PANIC: ");
  PanicPutText(reason);

  if (name != NULL)
  {
    PanicPutText(" [");
    PanicPutText(name);
    PanicPutText("]");
  }

  PanicPutText(" ");
  PanicPutHex(value);
  PanicPutText("\r\n");

  /* Nothing is recoverable from here, and stopping keeps the message as the
     last thing on the port instead of letting a fault storm bury it. */
  for (;;)
  {
  }
}

/* Both hooks are only reached when something already went wrong. Saying which
   task caused it, and how much heap was left, is what turns a board that went
   quiet into something findable without attaching a debugger. */
void vApplicationStackOverflowHook(TaskHandle_t xTask, char *pcTaskName)
{
  (void)xTask;

  PanicHalt("stack overflow", pcTaskName, 0);
}

void vApplicationMallocFailedHook(void)
{
  PanicHalt("heap agotado, quedaban", NULL, (unsigned long)xPortGetFreeHeapSize());
}

/* USER CODE END Application */

