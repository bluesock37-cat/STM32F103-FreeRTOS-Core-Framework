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
#include "cmsis_os.h"
#include <stdio.h>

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
/* Task Handles */
osThreadId_t defaultTaskHandle;
osThreadId_t sensorTaskHandle;
osThreadId_t controlTaskHandle;

/* Queue Handle */
osMessageQueueId_t dataQueueHandle;

volatile uint32_t g_simulated_adc_value = 100;
volatile uint32_t g_received_value = 0;
volatile osStatus_t status;

/* Task Attributes */
const osThreadAttr_t defaultTask_attributes = {
		.name = "defaultTask",
		.stack_size = 256 * 4,
		.priority = (osPriority_t) osPriorityNormal,
};

const osThreadAttr_t sensorTask_attributes = {
		.name = "sensorTask",
		.stack_size = 256 * 4,
		.priority = (osPriority_t) osPriorityBelowNormal,
};

const osThreadAttr_t controlTask_attributes = {
		.name = "controlTask",
		.stack_size = 256 * 4,
		.priority = (osPriority_t) osPriorityAboveNormal,
};

const osMessageQueueAttr_t dataQueue_attributes = {
		.name = "dataQueue"
};
/* USER CODE END Variables */

/* Private function prototypes -----------------------------------------------*/
/* USER CODE BEGIN FunctionPrototypes */
void StartDefaultTask(void *argument);
void StartSensorTask(void *argument);
void StartControlTask(void *argument);

void MX_FREERTOS_Init(void); /* FreeRTOS Initialization */

/**
 * @brief	FreeRTOS initialization and creation of threads/queues
 */
void MX_FREERTOS_Init(void) {
	/* Create Message Queue (Depth: 8, Size: unit32_t) */
	dataQueueHandle = osMessageQueueNew(8, sizeof(uint32_t), &dataQueue_attributes);

	/* Create Threads */
	defaultTaskHandle = osThreadNew(StartDefaultTask, NULL, &defaultTask_attributes);
	sensorTaskHandle = osThreadNew(StartSensorTask, NULL, &sensorTask_attributes);
	controlTaskHandle = osThreadNew(StartControlTask, NULL, &controlTask_attributes);
}

/**
 * @brief	Default Heartbeat Task (System Status)
 * #param	argument: Not used
 */
void StartDefaultTask(void *argument)
{
	/* USER CODE BEGIN StartDefaultTask */
	for(;;)
	{
		/* 1초 간격으로 보드 상태 시각화 */
		osDelay(1000);
	}
	/* USER CODE END StartDefaultTask */
}

/**
 * @brief	Sensor Acquisition Task (Producer)
 * @param	argument: Not used
 */
void StartSensorTask(void *argument)
{
	/* USER CODE BEGIN StartSensorTask */
	for(;;)
	{
		/* 가상의 센서 값 측정 (예: ADC 읽기) */
		g_simulated_adc_value += 50;
		if (g_simulated_adc_value > 2000) {
			g_simulated_adc_value = 100;
		}

		/* PC 터미널로 센서 수집 로그 출력 */
		printf("[SensorTask] ADC Data Generated: %lu\r\n", g_simulated_adc_value);

		/* 큐(Queue)로 센서 데이터 전송 (Timeout: 100ms) */
		osMessageQueuePut(dataQueueHandle, (void*)&g_simulated_adc_value, 0U, 100);
		osDelay(1000); /* 로그 관찰을 위해 1초(1000ms) 주기로 변경 */
	}
	/* USER CODE END StartSensorTask */
}

/**
 * @brief	Control and Output Task (Consumer)
 * @param	argument: Not used
 */
void StartControlTask(void *argument)
{
	/* USER CODE BEGIN StartControlTask */
	osStatus_t status;

	for(;;)
	{
		/* 큐로부터 데이터 수신 대기 (무한 대기 osWaitForever) */
		status = osMessageQueueGet(dataQueueHandle, (void*)&g_received_value, NULL, osWaitForever);

		if (status == osOK)
		{
			/* 버튼 클릭 이벤트(9999)가 수신된 경우 */
			if (g_received_value == 9999)
			{
				printf(" >> [ControlTask] Button(B1) Interrupt Event Received! Toggle LED.\r\n");
				/* LD2 (PA5) LED 상태 반전 */
				HAL_GPIO_TogglePin(GPIOA, GPIO_PIN_5);
			}

			/* 임계값 1000 이상일 경우 LD2(녹색 LED) 토글 및 고속 점멸 */
			else if (g_received_value > 1000)
			{
				HAL_GPIO_WritePin(LD2_GPIO_Port, LD2_Pin, GPIO_PIN_SET);
				osDelay(50);
				HAL_GPIO_WritePin(LD2_GPIO_Port, LD2_Pin, GPIO_PIN_RESET);
			}

			printf(" >> [ControlTask] Queue Rx Value: %lu\r\n", g_received_value);
		}
	}
	/* USER CODE END StartControlTask */
}

/**
 * @brief	외부 인터럽트 콜백 함수 (버튼 B1 클릭 감지)
 */
void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
	/* PC13 (B1 버튼) 인터럽트 발생 확인 */
	if (GPIO_Pin == B1_Pin || GPIO_Pin == GPIO_PIN_13)
	{
		/* 버튼 클릭 이벤트 코드 (예: 9999) */
		uint32_t btn_event_code = 9999;

		/* ISR(인터럽트) 내부에서 큐로 이벤트 전송 (Timeout은 반드시 0U 설정) */
		osMessageQueuePut(dataQueueHandle, (void*)&btn_event_code, 0U, 0U);
	}
}
/* USER CODE END FunctionPrototypes */

/* Private application code --------------------------------------------------*/
/* USER CODE BEGIN Application */

/* USER CODE END Application */

