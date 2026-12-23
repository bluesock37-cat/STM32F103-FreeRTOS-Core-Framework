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
/* 1. 이벤트 출처 구분 열거형 */
typedef enum {
	EVENT_TYPE_SENSOR = 0,	/* 센서 주기 수집 데이터 */
	EVENT_TYPE_BUTTON,		/* EXTI13 하드웨어 버튼 인터럽트 */
	EVENT_TYPE_UART_CMD		/* USART2 RX 키보드 명령어 인터럽트 */
} EventType_t;

/* 2. 큐 전송용 통합 메시지 구조체 */
typedef struct {
	EventType_t type;		/* 이벤트 타입 (SENSOR / BUTTON / UART_CMD) */
	uint32_t	value;		/* 실제 데이터 Payload (ADC 수치, ASCII 코드 등) */
} SystemEvent_t;
/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
/* USER CODE BEGIN Variables */
extern UART_HandleTypeDef huart2;	/* main.c에 정의된 huart2 참조 */
extern uint8_t g_uart_rx_byte;		/* main.c의 수신 버퍼 참고 */

/* Task Handles */
osThreadId_t defaultTaskHandle;
osThreadId_t sensorTaskHandle;
osThreadId_t controlTaskHandle;

/* Queue Handle */
osMessageQueueId_t dataQueueHandle;

volatile uint32_t g_simulated_adc_value = 100;
volatile uint32_t g_received_value = 0;
volatile uint32_t g_sensor_period_ms = 1000; /* 기본 센서 수집 주기: 1000ms */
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
/* dataQueue 생성 구문 (약 16개 메세지 저장) */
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
	/* 아이템 1개당 크기를 SystemEvent_t (8 Bytes)로 할당 */
	dataQueueHandle = osMessageQueueNew(16, sizeof(SystemEvent_t), &dataQueue_attributes);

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
	SystemEvent_t send_evt;

	for(;;)
	{
		/* 데이터 및 타입 세팅 */
		send_evt.type = EVENT_TYPE_SENSOR;
		send_evt.value = g_simulated_adc_value;

		/* 큐 전송 (구조체 주소 전달) */
		osMessageQueuePut(dataQueueHandle, &send_evt, 0U, 0U);

		/* PC 터미널로 센서 수집 로그 출력 */
		printf("[SensorTask] ADC Data Generated: %lu\r\n", send_evt.value);

		/* 가상의 센서 값 측정 (예: ADC 읽기) */
		g_simulated_adc_value += 50;
		if (g_simulated_adc_value > 2000) {
			g_simulated_adc_value = 100;
		}

		/* 고정 1000 대신 변수로 딜레이 주기 변경 */
		osDelay(g_sensor_period_ms);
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
	SystemEvent_t rx_evt;
	osStatus_t status;

	/* 수신 인터럽트 최초 개시 */
	HAL_UART_Receive_IT(&huart2, &g_uart_rx_byte, 1);

	for(;;)
	{
		/* 큐로부터 데이터 수신 대기 (무한 대기 osWaitForever) */
		status = osMessageQueueGet(dataQueueHandle, &rx_evt, NULL, osWaitForever);

		if (status == osOK)
		{
			/* 1차 분기: 이벤트 타입 검사 */
			switch (rx_evt.type)
			{
			case EVENT_TYPE_BUTTON:
				printf(" >> [ControlTask] Button(B1) Interrupt Event! Toggle LED.\r\n");
				HAL_GPIO_TogglePin(GPIOA, GPIO_PIN_5);
				break;
			case EVENT_TYPE_UART_CMD:
				/* 2차 분기: UART 키보드 명령어만 해석 */
				if (rx_evt.value == '1')
				{
					printf(" >> [CMD Received: '1'] LED FORCE ON\r\n");
					HAL_GPIO_WritePin(GPIOA, GPIO_PIN_5, GPIO_PIN_SET);
				}
				else if (rx_evt.value == '0')
				{
					printf(" >> [CMD Received: '0'] LED FORCE OFF\r\n");
					HAL_GPIO_WritePin(GPIOA, GPIO_PIN_5, GPIO_PIN_RESET);
				}
				else if (rx_evt.value == 't' || rx_evt.value == 'T')
				{
					printf(" >> [CMD Received: 't'] LED TOGGLE\r\n");
					HAL_GPIO_TogglePin(GPIOA, GPIO_PIN_5);
				}
				else if (rx_evt.value == 'f')
				{
					g_sensor_period_ms = 200;
					printf(" >> [CMD Received: 'f'] Sensor Period: FAST (200ms)\r\n");
				}
				else if (rx_evt.value == 's')
				{
					g_sensor_period_ms = 2000;
					printf(" >> [CMD Received: 's'] Sensor Period: SLOW (2000ms)\r\n");
				}
				else if (rx_evt.value == 'n')
				{
					g_sensor_period_ms = 1000;
					printf(" >> [CMD Received: 'n'] Sensor Period: NORMAL (1000ms)\r\n");
				}
				break;

			case EVENT_TYPE_SENSOR:
				/* 센서 수치 출력 (키보드/버튼과 완벽하게 격리됨) */
				printf(" >> [ControlTask] Sensor Value: %lu\r\n", rx_evt.value);
				break;

			default:
				break;

			}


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
		SystemEvent_t btn_evt;
		btn_evt.type = EVENT_TYPE_BUTTON;
		btn_evt.value = 1;	/* 버튼 1번 눌림 표시 */

		/* ISR(인터럽트) 내부에서 큐로 이벤트 전송 (Timeout은 반드시 0U 설정) */
		osMessageQueuePut(dataQueueHandle, &btn_evt, 0U, 0U);
	}
}

extern uint8_t g_uart_rx_byte;
extern UART_HandleTypeDef huart2;

/**
 * @brief UART 수신 완료 인터럽트 콜백 함수
 */
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
	if (huart->Instance == USART2)
	{
		SystemEvent_t uart_evt;
		uart_evt.type = EVENT_TYPE_UART_CMD;
		/* 입력받은 문자를 ASCII 코드 이벤트 수치로 큐에 전송 (예: '1'=0x31, '2'=0x32, 'r'=0x72 등) */
		uart_evt.value = (uint32_t)g_uart_rx_byte;

		/* ISR 내부 전송이므로 Timeout 0U 지정 */
		osMessageQueuePut(dataQueueHandle, &uart_evt, 0U, 0U);

		/* 다음 문자를 받기 위해 RX 인터럽트 재활성화 (재등록 필수) */
		HAL_UART_Receive_IT(&huart2, &g_uart_rx_byte, 1);
	}
}
/* USER CODE END FunctionPrototypes */

/* Private application code --------------------------------------------------*/
/* USER CODE BEGIN Application */

/* USER CODE END Application */

