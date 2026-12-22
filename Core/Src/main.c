/* USER CODE BEGIN Header */
/**
 ******************************************************************************
 * @file           : main.c
 * @brief          : Main program body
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
#include "main.h"
#include "adc.h"
#include "dma.h"
#include "tim.h"
#include "usart.h"
#include "usb.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define PWM_MAX       399U    // Matches TIM1 Auto-Reload Register (ARR) for 160 MHz
#define UART_CMD_LEN  32U     // Max characters per console line
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */
volatile uint8_t target_duty = 50; // Duty cycle in % (0 to 100). 50 = neutral/stop

static uint8_t uart_rx_byte = 0;
static char uart_line_buf[UART_CMD_LEN];
static uint8_t uart_line_idx = 0;
volatile uint8_t uart_cmd_ready = 0;
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */
void Motor_SetDutyCycle(uint8_t duty_percent);
static void Console_Send(const char *msg);
static void Console_ProcessCommand(char *cmd);
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/* USER CODE END 0 */

/**
 * @brief  The application entry point.
 * @retval int
 */
int main(void)
{

  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_DMA_Init();
  MX_ADC2_Init();
  MX_TIM1_Init();
  MX_TIM3_Init();
  MX_TIM8_Init();
  MX_USART2_UART_Init();
  MX_USART3_UART_Init();
  MX_USB_PCD_Init();
  /* USER CODE BEGIN 2 */
	// Set neutral duty cycle (50%) before enabling outputs so the motor stays stopped on boot
	Motor_SetDutyCycle(50);

	// Start both main (CHx) and complementary (CHxN) PWM channels
	HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_1);
	HAL_TIMEx_PWMN_Start(&htim1, TIM_CHANNEL_1);

	HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_2);
	HAL_TIMEx_PWMN_Start(&htim1, TIM_CHANNEL_2);

	// Welcome message and arm UART interrupt for 1st byte
	Console_Send("\r\n--- Motor Console Ready ---\r\n");
	Console_Send("Type 'duty <0..100>' (e.g., 'duty 75') or a number '0..100', then press Enter.\r\n> ");
	HAL_UART_Receive_IT(&huart3, &uart_rx_byte, 1);
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
	while (1)
	{
		if (uart_cmd_ready)
		{
			char local_cmd[UART_CMD_LEN];
			__disable_irq();
			strncpy(local_cmd, uart_line_buf, UART_CMD_LEN);
			local_cmd[UART_CMD_LEN - 1U] = '\0';
			uart_line_idx = 0;
			uart_cmd_ready = 0;
			__enable_irq();

			Console_ProcessCommand(local_cmd);
			Console_Send("> ");
		}

		Motor_SetDutyCycle(target_duty);
		HAL_Delay(10);
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
	}
  /* USER CODE END 3 */
}

/**
 * @brief System Clock Configuration
 * @retval None
 */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Configure the main internal regulator output voltage
  */
  HAL_PWREx_ControlVoltageScaling(PWR_REGULATOR_VOLTAGE_SCALE1_BOOST);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI|RCC_OSCILLATORTYPE_HSI48;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.HSI48State = RCC_HSI48_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSI;
  RCC_OscInitStruct.PLL.PLLM = RCC_PLLM_DIV1;
  RCC_OscInitStruct.PLL.PLLN = 20;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
  RCC_OscInitStruct.PLL.PLLQ = RCC_PLLQ_DIV2;
  RCC_OscInitStruct.PLL.PLLR = RCC_PLLR_DIV2;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_4) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */
/**
 * @brief  Sets PWM duty cycle directly (0 to 100%) across complementary H-bridge channels.
 * @param  duty_percent: Duty cycle from 0 to 100 (%). 50% = neutral/stop.
 */
void Motor_SetDutyCycle(uint8_t duty_percent)
{
	// Clamp input to [0, 100] so CCR stays safely within [0, PWM_MAX]
	if (duty_percent > 100U)
	{
		duty_percent = 100U;
	}

	// Map [0, 100]% directly to [0, PWM_MAX]
	uint32_t ccr = (((uint32_t)duty_percent + 7) * (uint32_t)PWM_MAX) / 100U;

	__HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, ccr);
	__HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_2, PWM_MAX - ccr);
}

static void Console_Send(const char *msg)
{
	HAL_UART_Transmit(&huart2, (uint8_t *)msg, (uint16_t)strlen(msg), 100U);
}

static void Console_ProcessCommand(char *cmd)
{
	char reply[80];

	// Trim leading spaces
	while (*cmd == ' ' || *cmd == '\t')
	{
		cmd++;
	}

	if (*cmd == '\0')
	{
		return;
	}

	int val = -1;
	if (strncmp(cmd, "duty ", 5) == 0)
	{
		val = atoi(cmd + 5);
	}
	else if (strcmp(cmd, "stop") == 0)
	{
		val = 50;
	}
	else if (cmd[0] >= '0' && cmd[0] <= '9')
	{
		val = atoi(cmd);
	}
	else
	{
		Console_Send("Unknown command. Use 'duty <0..100>', '<0..100>', or 'stop'.\r\n");
		return;
	}

	if (val < 0)
	{
		val = 0;
	}
	else if (val > 100)
	{
		val = 100;
	}

	target_duty = (uint8_t)val;
	snprintf(reply, sizeof(reply), "Duty cycle set to %u%%\r\n", (unsigned int)target_duty);
	Console_Send(reply);
}

void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
	if (huart->Instance == USART3)
	{
		char c = (char)uart_rx_byte;

		if (c == '\r' || c == '\n')
		{
			if (!uart_cmd_ready)
			{
				uart_line_buf[uart_line_idx] = '\0';
				uart_cmd_ready = 1;
			}
			Console_Send("\r\n");
		}
		else if (c == '\b' || c == 127) // Backspace / Delete
		{
			if (uart_line_idx > 0U)
			{
				uart_line_idx--;
				Console_Send("\b \b");
			}
		}
		else if (!uart_cmd_ready && uart_line_idx < (UART_CMD_LEN - 1U))
		{
			uart_line_buf[uart_line_idx++] = c;
			HAL_UART_Transmit(&huart3, &uart_rx_byte, 1U, 10U); // Echo typed character
		}

		// Re-arm interrupt for the next byte
		HAL_UART_Receive_IT(&huart3, &uart_rx_byte, 1U);
	}
}
/* USER CODE END 4 */

/**
 * @brief  Period elapsed callback in non blocking mode
 * @note   This function is called  when TIM6 interrupt took place, inside
 * HAL_TIM_IRQHandler(). It makes a direct call to HAL_IncTick() to increment
 * a global variable "uwTick" used as application time base.
 * @param  htim : TIM handle
 * @retval None
 */
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
  /* USER CODE BEGIN Callback 0 */

  /* USER CODE END Callback 0 */
  if (htim->Instance == TIM6)
  {
    HAL_IncTick();
  }
  /* USER CODE BEGIN Callback 1 */

  /* USER CODE END Callback 1 */
}

/**
 * @brief  This function is executed in case of error occurrence.
 * @retval None
 */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
	/* User can add his own implementation to report the HAL error return state */
	__disable_irq();
	while (1)
	{
	}
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
 * @brief  Reports the name of the source file and the source line number
 *         where the assert_param error has occurred.
 * @param  file: pointer to the source file name
 * @param  line: assert_param error line source number
 * @retval None
 */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
	/* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
