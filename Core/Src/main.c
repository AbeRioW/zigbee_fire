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
#include "usart.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <stdio.h>
#include <string.h>
#include "stm32f1xx_hal_flash.h"
#include "stm32f1xx_hal_flash_ex.h"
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

/* USER CODE BEGIN PV */

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
uint16_t mq2_value = 0;
uint16_t mq5_value = 0;
char buffer[50];
char uart_buffer[50]; // 专门用于串口中断的缓冲区
uint8_t hcsr505_counter = 0;
uint16_t mq2_threshold = 2000;
uint16_t mq5_threshold = 3600;

// 串口接收相关变量
#define RX_BUFFER_SIZE 20
uint8_t rx_buffer[RX_BUFFER_SIZE];
uint8_t rx_index = 0;

// Flash存储相关变量
#define FLASH_USER_START_ADDR   0x0801FC00  // 使用最后一页的起始地址
#define FLASH_USER_END_ADDR     0x08020000  // Flash结束地址
#define FLASH_PAGE_SIZE         2048         // 页大小2KB

// Flash数据结构
typedef struct {
  uint32_t magic;      // 魔数，用于验证数据有效性
  uint16_t mq2_threshold;
  uint16_t mq5_threshold;
  uint32_t checksum;  // 校验和
} FlashData;

#define FLASH_MAGIC_NUMBER 0x5A5A5A5A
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
  MX_ADC1_Init();
  MX_ADC2_Init();
  MX_USART3_UART_Init();
  MX_USART1_UART_Init();
  /* USER CODE BEGIN 2 */
  
  // 从Flash读取阈值
  read_thresholds_from_flash();
  
  // 启动串口接收中断
  HAL_UART_Receive_IT(&huart3, &rx_buffer[rx_index], 1);

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
    // 读取MQ2传感器值（ADC1）
    HAL_ADC_Start(&hadc1);
    if (HAL_ADC_PollForConversion(&hadc1, 100) == HAL_OK)
    {
      mq2_value = HAL_ADC_GetValue(&hadc1);
    }
    HAL_ADC_Stop(&hadc1);
    
    // 读取MQ5传感器值（ADC2）
    HAL_ADC_Start(&hadc2);
    if (HAL_ADC_PollForConversion(&hadc2, 100) == HAL_OK)
    {
      mq5_value = HAL_ADC_GetValue(&hadc2);
    }
    HAL_ADC_Stop(&hadc2);
    
    // 格式化数据并通过串口发送
    sprintf(buffer, "MQ2: %d, MQ5: %d\r\n", mq2_value, mq5_value);
    HAL_UART_Transmit(&huart3, (uint8_t*)buffer, strlen(buffer), 100);
    
    // 检测HCSR505传感器
    if (HAL_GPIO_ReadPin(hcsr505_GPIO_Port, hcsr505_Pin) == GPIO_PIN_SET)
    {
      hcsr505_counter++;
      if (hcsr505_counter >= 5)
      {
        // 连续5次检测到高电平，发送有人靠近的信息
        if (hcsr505_counter == 5) // 只发送一次消息
        {
          sprintf(uart_buffer, "Person detected!\r\n");
          HAL_UART_Transmit(&huart3, (uint8_t*)uart_buffer, strlen(uart_buffer), 100);
        }
        // 保持计数器为5，以便后续控制逻辑使用
        hcsr505_counter = 5;
      }
    }
    else
    {
      hcsr505_counter = 0; // 检测到低电平，重置计数器
    }
    
    // 检测MQ2阈值，控制继电器状态（仅在检测到人的情况下）
    if (hcsr505_counter >= 5 && mq2_value > mq2_threshold)
    {
      // 检测到人且MQ2检测到的值大于阈值，拉高LAY开启继电器
      HAL_GPIO_WritePin(LAY_GPIO_Port, LAY_Pin, GPIO_PIN_SET);
    }
    else
    {
      // 未检测到人或MQ2检测到的值小于等于阈值，拉低LAY关闭继电器
      HAL_GPIO_WritePin(LAY_GPIO_Port, LAY_Pin, GPIO_PIN_RESET);
    }
    
    // 检测MQ5阈值，控制LED和BEEP状态（仅在检测到人的情况下）
    if (hcsr505_counter >= 5 && mq5_value > mq5_threshold)
    {
      // 检测到人且MQ5检测到的值大于阈值，拉低LED和BEEP使两者工作
      HAL_GPIO_WritePin(LED_GPIO_Port, LED_Pin, GPIO_PIN_RESET);
      HAL_GPIO_WritePin(BEEP_GPIO_Port, BEEP_Pin, GPIO_PIN_RESET);
    }
    else
    {
      // 未检测到人或MQ5检测到的值小于等于阈值，拉高LED和BEEP
      HAL_GPIO_WritePin(LED_GPIO_Port, LED_Pin, GPIO_PIN_SET);
      HAL_GPIO_WritePin(BEEP_GPIO_Port, BEEP_Pin, GPIO_PIN_SET);
    }
    
    // 延时1秒
    HAL_Delay(2000);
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
  RCC_PeriphCLKInitTypeDef PeriphClkInit = {0};

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.HSEPredivValue = RCC_HSE_PREDIV_DIV1;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLMUL = RCC_PLL_MUL9;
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
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
  {
    Error_Handler();
  }
  PeriphClkInit.PeriphClockSelection = RCC_PERIPHCLK_ADC;
  PeriphClkInit.AdcClockSelection = RCC_ADCPCLK2_DIV6;
  if (HAL_RCCEx_PeriphCLKConfig(&PeriphClkInit) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */

/**
  * @brief  计算校验和
  * @param  data: 数据指针
  * @param  len: 数据长度
  * @retval 校验和
  */
uint32_t calculate_checksum(uint8_t* data, uint32_t len)
{
  uint32_t checksum = 0;
  for (uint32_t i = 0; i < len; i++)
  {
    checksum += data[i];
  }
  return checksum;
}

/**
  * @brief  从Flash读取阈值
  * @retval None
  */
void read_thresholds_from_flash(void)
{
  FlashData* flash_data = (FlashData*)FLASH_USER_START_ADDR;
  
  // 检查魔数是否正确
  if (flash_data->magic == FLASH_MAGIC_NUMBER)
  {
    // 计算校验和
    uint32_t calculated_checksum = calculate_checksum((uint8_t*)flash_data, sizeof(FlashData) - sizeof(uint32_t));
    
    // 验证校验和
    if (calculated_checksum == flash_data->checksum)
    {
      // 数据有效，读取阈值
      mq2_threshold = flash_data->mq2_threshold;
      mq5_threshold = flash_data->mq5_threshold;
    }
  }
}

/**
  * @brief  将阈值保存到Flash
  * @retval None
  */
void save_thresholds_to_flash(void)
{
  FlashData flash_data;
  HAL_StatusTypeDef status;
  FLASH_EraseInitTypeDef erase_init;
  uint32_t page_error = 0;
  
  // 准备数据
  flash_data.magic = FLASH_MAGIC_NUMBER;
  flash_data.mq2_threshold = mq2_threshold;
  flash_data.mq5_threshold = mq5_threshold;
  flash_data.checksum = calculate_checksum((uint8_t*)&flash_data, sizeof(FlashData) - sizeof(uint32_t));
  
  // 解锁Flash
  HAL_FLASH_Unlock();
  
  // 擦除Flash页（使用页地址）
  erase_init.TypeErase = FLASH_TYPEERASE_PAGES;
  erase_init.PageAddress = FLASH_USER_START_ADDR;
  erase_init.Banks = FLASH_BANK_1;
  erase_init.NbPages = 1;
  status = HAL_FLASHEx_Erase(&erase_init, &page_error);
  
  if (status == HAL_OK)
  {
    // 写入数据到Flash
    uint8_t* data_ptr = (uint8_t*)&flash_data;
    for (uint32_t i = 0; i < sizeof(FlashData); i += 2)
    {
      uint16_t data = (data_ptr[i] << 8) | data_ptr[i + 1];
      status = HAL_FLASH_Program(FLASH_TYPEPROGRAM_HALFWORD, FLASH_USER_START_ADDR + i, data);
      if (status != HAL_OK)
      {
        break;
      }
    }
  }
  
  // 锁定Flash
  HAL_FLASH_Lock();
}

/**
  * @brief  UART Rx Transfer completed callback
  * @param  huart: UART handle
  * @retval None
  */
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
  if (huart->Instance == USART3)
  {
    // 检查是否接收到换行符或回车符
    if (rx_buffer[rx_index] == '\r' || rx_buffer[rx_index] == '\n')
    {
      // 结束字符串
      rx_buffer[rx_index] = '\0';
      
      // 打印接收到的数据
      printf("Received: %s\r\n", (char*)rx_buffer);
      
      // 解析接收到的数据
      if (strstr((char*)rx_buffer, "MQ2:") != NULL)
      {
        // 解析MQ2阈值
        uint16_t threshold = atoi((char*)rx_buffer + 4);
        // 检查阈值范围
        if (threshold >= 0 && threshold <= 4000)
        {
          mq2_threshold = threshold;
          // 发送设置成功信息
          sprintf(uart_buffer, "MQ2 threshold set to: %d, Success\r\n", mq2_threshold);
          HAL_UART_Transmit(&huart3, (uint8_t*)uart_buffer, strlen(uart_buffer), 100);
          // 保存到Flash（在发送消息后保存，避免阻塞）
          save_thresholds_to_flash();
        }
        else
        {
          // 发送设置失败信息
          sprintf(uart_buffer, "MQ2 threshold set failed, Invalid range (0-4000)\r\n");
          HAL_UART_Transmit(&huart3, (uint8_t*)uart_buffer, strlen(uart_buffer), 100);
        }
      }
      else if (strstr((char*)rx_buffer, "MQ5:") != NULL)
      {
        // 解析MQ5阈值
        uint16_t threshold = atoi((char*)rx_buffer + 4);
        // 检查阈值范围
        if (threshold >= 0 && threshold <= 4000)
        {
          mq5_threshold = threshold;
          // 发送设置成功信息
          sprintf(uart_buffer, "MQ5 threshold set to: %d, Success\r\n", mq5_threshold);
          HAL_UART_Transmit(&huart3, (uint8_t*)uart_buffer, strlen(uart_buffer), 100);
          // 保存到Flash（在发送消息后保存，避免阻塞）
          save_thresholds_to_flash();
        }
        else
        {
          // 发送设置失败信息
          sprintf(uart_buffer, "MQ5 threshold set failed, Invalid range (0-4000)\r\n");
          HAL_UART_Transmit(&huart3, (uint8_t*)uart_buffer, strlen(uart_buffer), 100);
        }
      }
      else if (strstr((char*)rx_buffer, "read") != NULL)
      {
        // 发送MQ2和MQ5的阈值
        sprintf(uart_buffer, "MQ2 threshold: %d, MQ5 threshold: %d\r\n", mq2_threshold, mq5_threshold);
        HAL_UART_Transmit(&huart3, (uint8_t*)uart_buffer, strlen(uart_buffer), 100);
      }
      
      // 重置接收索引
      rx_index = 0;
    }
    else
    {
      // 继续接收数据
      rx_index++;
      // 防止缓冲区溢出
      if (rx_index >= RX_BUFFER_SIZE - 1)
      {
        rx_index = 0;
      }
    }
    
    // 重新启动接收中断
    HAL_UART_Receive_IT(&huart3, &rx_buffer[rx_index], 1);
  }
}

/* USER CODE END 4 */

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
