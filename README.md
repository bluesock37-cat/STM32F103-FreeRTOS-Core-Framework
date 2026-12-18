NUCLEO-F103RB 보드와 FreeRTOS(CMSIS-OS v2)를 활용하여 하드웨어 인터럽트(EXTI), UART 수신(RX) 키보드 제어 인터럽트 및 동적 동작 주기 변경, 태스크 간 메시지 큐 통신(osMessageQueue), UART printf 실시간 로그 모니터링 체계를 구축한 임베디드 실시간 시스템(RTOS) 개발 포트폴리오입니다.

---

프로젝트 개요 (Project Overview)

본 프로젝트는 단일 스레드 기반 순차 실행 방식의 한계를 극복하고, 하드웨어 및 통신 이벤트에 반응하는 실시간 응답성과 양방향 제어 멀티태스킹 아키텍처를 검증하기 위해 구축되었습니다.
목표 : RTOS 커널 스케줄링, 비동기 인터럽트 이벤트 처리, 양방향 시리얼 제어, 메모리 최적화 및 디버깅 기법 내재화

핵심 개발 내용 :
	FreeRTOS (CMSIS-OS v2) 기반 독립 센서/제어 태스크 멀티태스킹
	하드웨어 EXTI 인터럽트 및 UART RX 수신 인터럽트와 메시지 큐 연동 (Decoupled Event Handling)
	PC 키보드 명령어 입력('1', '0', 't', 'f', 's', 'n') 기반 LED 양방향 액추에이터 제어 및 수집 주기 동적 변경 (Command Interpreter)
	단일 값 전송의 데이터 오염(Data Contamination) 방지를 위한 구조체 기반 큐 메시지 아키텍처 설계
	ST-LINK Virtual COM Port 기반 USART2 printf 리디렉션 모니터링
	메모리 오버플로우 및 컴파일러 레지스터 최적화 버그 디버깅 및 해결

---

개발 환경 및 사양 (Tech Stack)

| 구분                | 사양 및 도구                                                                         |
| ----------------- | ------------------------------------------------------------------------------- |
| Hardware          | NUCLEO-F103RB (MCU: STM32F103RBT6, ARM Cortex-M3, 72MHz, Flash 128KB, RAM 20KB) |
| Development Tool  | STM32CubeIDE, STM32CubeMX                                                       |
| RTOS / Library    | FreeRTOS (CMSIS-OS v2 Interface), STM32Cube HAL                                 |
| Debugging / Tools | ST-Link/V2-1 (SWD GDB Debugger), PuTTY / Serial Terminal (115200 Baud)      |

---

시스템 아키텍처 (System Architecture)
```
[ Hardware Layer ] 
   ├── PC13 Push Button (B1) ──> EXTI13 Interrupt (Falling Edge) 
   ├── PC Terminal Keyboard -> USART2 RX Interrupt (1-Byte IT Buffer)
   └── PA5 User LED (LD2) <── GPIO Output Control 

[ RTOS Core & Inter-Task Communication ] 
   ├── EXTI13 ISR (Button Event) ─────► [ osMessageQueue ] ─── (Event: BUTTON_PUSH / 9999) 
   ├── USART2 RX ISR (Keyboard Cmd) ──► [ osMessageQueue ] ─── (Event: UART_CMD / ASCII) 
   │ 										   ▲ 
   ├── SensorTask (Priority: BelowNormal) ─────┘ ─── (Event: SENSOR_DATA / Dynamic Period) 
   │ 	└── Dynamic Delay Loop (g_sensor_period_ms: 200 ~ 2000ms)
   │ 
   └── ControlTask (Priority: AboveNormal)         
        └── Queue Get (Wait Forever) -> Event Analysis -> LED Toggle / UART Log 

[ Hardware Timebase & Monitoring ] 
   ├── TIM4 Timer ───────────────► HAL Timebase Source (1ms SysTick separation) 
   └── USART2 TX (PA2/PA3) ─────────► ST-LINK Virtual COM Port (printf Redirection)
```

---

핵심 구현 내용 (Key Implementations)

1. 타임베이스(Timebase Source) 이원화
	FreeRTOS의 SysTick 독점으로 인한 HAL_Delay() 무한 대기 현상을 방지하기 위해, HAL 라이브러리 타임베이스에 TIM4 하드웨어 타이머를 할당하여 OS 타임 슬라이싱과 HAL 타임베이스를 분리함.

2. 하드웨어 인터럽트(ISR)와 태스크 간 비동기 메시지 큐 통신
	버튼 눌림(PC13 / EXTI13) 발생 시, ISR 내에서 CPU 대기(Block) 상태가 발생하지 않도록 Timeout 0U 옵션으로 osMessageQueuePut()을 호출하여 이벤트 코드(9999)를 제어 태스크로 비동기 전송.

3. USART2 수신(RX) 인터럽트 기반 양방향 명령어 제어
    PC 시리얼 터미널 키보드 입력을 처리하기 위해 1바이트 수신 인터럽트(HAL_UART_Receive_IT) 및 콜백 함수(HAL_UART_RxCpltCallback) 구현.
	수신 완료 콜백 내부에서 인터럽트를 연속 재등록하고, LED 제어 명령('1', '0', 't') 및 센서 수집 주기 동적 조절 명령('f': 200ms, 's': 2000ms, 'n': 1000ms) 수신 시 SensorTask 및 하드웨어 동작 상태를 실시간 변경.

4. 구조체 기반 메시지 큐 아키텍처 (SystemEvent_t)
	단일 정수형 큐 전송 시 발생할 수 있는 데이터 오염(Data Contamination)을 방지하기 위해 EventType과 Payload를 결합한 구조체 타입 큐 설계로 이벤트 식별 엄격성 확보.

5. USART2 printf 시스템 콜 리디렉션
	Low-level C 라이브러리의 \_write() 함수를 재정의하여 HAL_UART_Transmit() 와 연결, 별도의 외부 시리얼 모듈 없이도 USB 연결만으로 PC 터미널로 디버깅 로그 출력.

---

실전 트러블슈팅 및 문제 해결 (Troubleshooting)

현업 실무 개발 환경에서 빈번히 발생하는 4가지 핵심 버그를 디버거로 직접 추적하고 해결하였습니다.

1. FreeRTOS Heap Memory 부족으로 인한 태스크 생성 실패
	문제 현상 : SensorTask 생성 후 마지막 ControlTask 진입 불가 및 태스크 먹통 현상 발생.
	원인 분석 : GDB Live Expressions 디버깅 결과 controlTaskHandle 값이 0x00000000(NULL) 반환 확인. RTOS 동적 힙 메모리(TOTAL_HEAP_SIZE) 부족으로 태스크 할당 실패.
	해결 방안 :
		TOTAL_HEAP_SIZE를 3KB에서 8KB로 확장 (STM32F103RB 20KB RAM 스펙에 맞춰 최적화).
		태스크 스택 크기(stack_size)를 각 128 * 4 (512 Bytes)로 재계산 및 조율하여 시스템 안정화.

2. GDB Live Expressions Failed to evaluate expression 에러
	문제 현상 : 디버그 실행 중 관찰 변수가 Live Expressions 패널에서 표시 실패.
	원인 분석 : 변수가 태스크 함수 내부의 지역 변수(Stack)로 선언되어 고정된 RAM 주소를 갖지 못했거나, 컴파일러 최적화로 인해 CPU 레지스터에만 띄워지고 RAM 메모리에는 쓰이지 않았음.
	해결 방안 :
		변수 위치를 함수 밖 전역 영역으로 이동.
		volatile 키워드를 적용하여 컴파일러가 레지스터 최적화를 건너뛰고 매번 RAM 메모리 주소에 즉시 기록하도록 보장.

3. C 스코프 중복 선언으로 인한 데이터 미갱신 현상
	문제 현상 : 전역 변수로 선언한 g_received_value가 Live Expressions에서 초기값 0으로 고정됨.
	원인 분석 : StartControlTask 내부에 동명의 지역 변수(uint32_t g_received_value;)가 남아있어 C 언어 스코프 우선순위에 의해 전역 변수가 감추어짐(Shadowing).
	해결 방안 : 함수 내부의 지역 변수 재선언 구문을 완벽히 제거하여 전역 주소(&g_received_value)에 직접 수신 데이터가 기록되도록 수정.

4. 컴파일러 헤더 미포함 및 빌드 에러
	문제 현상 : implicit declaration of function 'printf', unknown type name 'UART_HandleTypeDef' 빌드 오류.
	원인 분석 : freertos.c에 <stdio.h> 미포함, main.c 내 \_write() 정의 시 main.h 헤더보다 상단에 선언문 위치.
	해결 방안 : 헤더 순서 정렬 및 extern UART_HandleTypeDef huart2; 명시적 참조 선언을 통해 해결.

5. 단일 정수 큐 구조의 데이터 오염(Data Contamination) 및 오동작 가능성 포착
	문제 현상 : 센서(ADC) 데이터 수치(예: 49, 116)가 키보드 ASCII 코드('1', 't') 또는 버튼 이벤트 코드(9999)와 우연히 일치할 경우 의도치 않은 제어 동작(LED 온/오프/토글)이 유발되는 구조적 한계 발견.
	원인 분석 : 큐 데이터에 출처 정보(Source Tag) 없이 순수 수치(Value)만 담겨 전송되어 ControlTask가 이벤트를 오인함.
	해결 방안: 

	```
	typedef enum { EVENT_TYPE_SENSOR = 0, EVENT_TYPE_BUTTON, EVENT_TYPE_UART_CMD } EventType_t;
	typedef struct { EventType_t type; uint32_t value; } SystemEvent_t;

	```	

	이벤트 타입(ID)과 실제 값(Value)을 포함하는 구조체 기반 메시지 큐(SystemEvent_t)로 고도화하여 식별 엄격성을 확보함.

---

### 검증 및 출력 결과 (Verification Log) 

<table>
	<theader>  
		<tr> 
			<td align="center" width="50%"><b>NUCLEO-F103RB 보드 동작 (GIF)</b></td> 
			<td align="center" width="50%"><b>PuTTY 시리얼 터미널 로그 (PNG)</b></td> 
		</tr>  
	</theader>
	<tbody>	
		<tr> 
			<td align="center">  
				<img src="docs/images/board_demo.gif" width="100%" alt="Board Demo Button"/>
			</td> 
			<td align="center">  
				<img src="docs/images/putty_log.png" width="100%" alt="PuTTY Log Button"/>
			</td> 
		</tr> 
		<tr> 
			<td align="left" colspan="2"> 
				<b>동작 1 (버튼 제어)</b>: 보드의 파란색 버튼(B1)을 누르면 EXTI13 하드웨어 인터럽트가 발생하여 <code>ControlTask</code>에 의해 LED(LD2)가 반전(Toggle)되고 실시간 로그가 출력됩니다. 
			</td> 
		</tr>  
		<tr> 
			<td align="center">  
				<img src="docs/images/board_demo_1-1.gif" width="100%" alt="Board Demo Keyboard"/>
			</td> 
			<td align="center">  
				<img src="docs/images/putty_log_1-1.png" width="100%" alt="PuTTY Log Keyboard"/>
			</td> 
		</tr> 
		<tr> 
			<td align="left" colspan="2">
				<b>동작 2 (키보드 제어)</b>: PC 터미널에서 <code>'t'</code> 키를 입력하면 USART2 RX 인터럽트가 발생하여 <code>ControlTask</code>에 의해 LED(LD2)가 토글 제어됩니다. 
			</td> 
		</tr>  
		<tr> 
		<td align="center">
			<img src="docs/images/board_demo_1-2-s.gif" width="31%" alt="Slow 2000ms"/>
			<img src="docs/images/board_demo_1-2-n.gif" width="31%" alt="Normal 1000ms"/>
			<img src="docs/images/board_demo_1-2-f.gif" width="31%" alt="Fast 200ms"/>     
			<br /><sub><b>[SLOW (s) / NORMAL (n) / FAST (f)]</b></sub> 
		</td> 
		<td align="center">  
			<img src="docs/images/putty_log_1-2.gif" width="100%" alt="PuTTY Log Period"/>
		</td> 
		</tr> 
		<tr> 
			<td align="left" colspan="2"> 
				<b>동작 3 (주기 동적 변경)</b>: PC 터미널에서 <code>'s'</code>(2000ms), <code>'n'</code>(1000ms), <code>'f'</code>(200ms) 키를 입력하면 센서 수집 주기가 동적으로 변경되어 실시간 로그에 반영됩니다. 
			</td> 
		</tr>
	</tbody>
</table>

---

향후 확장 로드맵 (Future Extensions)

1. ~~양방향 시리얼 제어 (UART RX Interrupt)~~ (구현 및 검증 완료)
	~~PC 터미널에서 제어 명령어 (키보드 입력) 수신 시 수집 주기 및 동작 모드 동적 변경~~

2. 센서 및 디스플레이 모듈 연동
	I2C 센서(BMP180/MPU6050) 데이터 수집 및 SPI TFT 디스플레이 실시간 출력

3. micro-ROS 미들웨어 연동
	ROS2 메시지 패싱 미들웨어를 올리고 자율주행 로봇 센서 노드/모터 제어 노드로 확장

4. 구조체 기반 큐(SystemEvent_t) 아키텍처 설계 (설계 및 한계점 극복 방안 정립 완료)