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
#include "dma.h"
#include "tim.h"
#include "usart.h"
#include "usb_otg.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "usbd_hid_keyboard.h"
extern USBD_HandleTypeDef hUsbDevice; // 声明全局 USB 句柄
#include "usbd_cdc_acm.h"
#include <stdbool.h> // 修复 bool 报错
#include "tim.h"
#include "usb_device.h"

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
uint8_t hid_report[17] = {0};      // 当前生成的报告
uint8_t last_hid_report[17] = {0}; // 记录上一次发送的报告（用于对比优化）

uint8_t pa_connected_mask = 0;     // 记录 PA0-7 的连接状态
const uint8_t pa_keycodes[8] = {0x1A, 0x08, 0x07, 0x06, 0x1B, 0x1D, 0x04, 0x14}; // w,e,d,c,x,z,a,q

#define NUM_LEDS 16 // 确保这里是16
#define RESET_PULSES 60
#define WS2812_BUFFER_SIZE (NUM_LEDS * 24 + RESET_PULSES)

uint16_t ws2812_buffer[WS2812_BUFFER_SIZE] = {0};

FadeState_t ButtonFades[8] = {0}; // 8个按键的渐变状态

uint32_t lastTick = 0;            // 记录上次更新的时间

void WS2812_ClearAll(void) {
    for (int i = 0; i < NUM_LEDS * 24; i++) {
        ws2812_buffer[i] = 34;
    }
    for (int i = NUM_LEDS * 24; i < WS2812_BUFFER_SIZE; i++) {
        ws2812_buffer[i] = 0;
    }
}
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
/**
 * @brief 设置单个灯珠的颜色
 * @param led_index 灯珠序号 (从0开始)
 * @param r 红色 (0-255)
 * @param g 绿色 (0-255)
 * @param b 蓝色 (0-255)
 */
void WS2812_SetColor(uint16_t led_index, uint8_t r, uint8_t g, uint8_t b) {
    if(led_index >= NUM_LEDS) return;

    // WS2812B 的数据顺序是 GRB
    uint32_t color = (g << 16) | (r << 8) | b;

    for (int i = 0; i < 24; i++) {
        // 从高位开始取数据
        if (color & (1 << (23 - i))) {
            ws2812_buffer[led_index * 24 + i] = 67; // 1码
        } else {
            ws2812_buffer[led_index * 24 + i] = 34; // 0码
        }
    }
}

/**
 * @brief 触发DMA发送数据
 */
void WS2812_Send(void) {
	HAL_TIM_PWM_Stop(&htim4, TIM_CHANNEL_4);
	HAL_DMA_Abort(htim4.hdma[TIM_DMA_ID_UPDATE]);


    // 确保缓冲区的尾部全为0，用于产生复位信号并将最后电平拉低
    for(int i = NUM_LEDS * 24; i < WS2812_BUFFER_SIZE; i++){
        ws2812_buffer[i] = 0;
    }

    // 清除可能存在的DMA传输完成标志
    __HAL_DMA_CLEAR_FLAG(htim4.hdma[TIM_DMA_ID_UPDATE], __HAL_DMA_GET_TC_FLAG_INDEX(htim4.hdma[TIM_DMA_ID_UPDATE]));

    // 启动DMA，目标地址手动指向TIM4的CCR4寄存器
    HAL_DMA_Start(htim4.hdma[TIM_DMA_ID_UPDATE],
                  (uint32_t)ws2812_buffer,
                  (uint32_t)&htim4.Instance->CCR4,
                  WS2812_BUFFER_SIZE);

    // 开启定时器的Update DMA请求
    __HAL_TIM_ENABLE_DMA(&htim4, TIM_DMA_UPDATE);

    // 开启PWM输出 (通道4)
    HAL_TIM_PWM_Start(&htim4, TIM_CHANNEL_4);
}

// 颜色平滑移动计算
uint8_t move_toward(uint8_t current, uint8_t target, uint8_t step) {
    if (current < target) {
        return (target - current < step) ? target : current + step;
    } else if (current > target) {
        return (current - target < step) ? target : current - step;
    }
    return target;
}

// 渐变驱动函数
void WS2812_Update_Fades(void) {
    if (HAL_GetTick() - lastTick < 30) return; // 每10ms更新一次 (100fps)
    lastTick = HAL_GetTick();

    bool changed = false;
    for (int i = 0; i < 8; i++) {
        if (ButtonFades[i].currR != ButtonFades[i].targetR ||
            ButtonFades[i].currG != ButtonFades[i].targetG ||
            ButtonFades[i].currB != ButtonFades[i].targetB) {

            uint8_t s = ButtonFades[i].step;
            if (s == 0) s = 5; // 默认步长

            ButtonFades[i].currR = move_toward(ButtonFades[i].currR, ButtonFades[i].targetR, s);
            ButtonFades[i].currG = move_toward(ButtonFades[i].currG, ButtonFades[i].targetG, s);
            ButtonFades[i].currB = move_toward(ButtonFades[i].currB, ButtonFades[i].targetB, s);

            // 更新缓冲区：1个按键对应2个灯珠
            WS2812_SetColor(i * 2,     ButtonFades[i].currR, ButtonFades[i].currG, ButtonFades[i].currB);
            WS2812_SetColor(i * 2 + 1, ButtonFades[i].currR, ButtonFades[i].currG, ButtonFades[i].currB);
            changed = true;
        }
    }

    if (changed) {
        WS2812_Send(); // 只有颜色变了才触发DMA发送
    }
}

/**
 * @brief 设置按键的目标颜色和渐变速度
 * @param step 步长，255 表示立即变化，较小的值表示缓慢渐变
 */
void WS2812_SetButtonTarget(uint8_t btn_index, uint8_t r, uint8_t g, uint8_t b, uint8_t step) {
    if (btn_index >= 8) return;

    ButtonFades[btn_index].targetR = r;
    ButtonFades[btn_index].targetG = g;
    ButtonFades[btn_index].targetB = b;
    ButtonFades[btn_index].step = (step == 0) ? 255 : step; // 0通常代表最快或立即触发

    // 如果步长是 255，直接同步当前颜色以实现立即响应
    if (step == 255) {
        ButtonFades[btn_index].currR = r;
        ButtonFades[btn_index].currG = g;
        ButtonFades[btn_index].currB = b;
        WS2812_SetColor(btn_index * 2, r, g, b);
        WS2812_SetColor(btn_index * 2 + 1, r, g, b);
    }
}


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
  MX_USB_OTG_FS_PCD_Init();
  MX_USART1_UART_Init();
  MX_TIM4_Init();
  /* USER CODE BEGIN 2 */
  MX_USB_DEVICE_Init();

  hid_report[0] = 0x01;


  // 1. 上电后，仅需调用这一次！把整个显存“打底”成合法的黑屏信号。
    // 以后串口通信时，再也不要调用这个函数了！
    WS2812_ClearAll();

    // --- 测试开始 ---

   for(int i = 0; i<16; i++) {
	   WS2812_SetColor(i, 255, 255, 255);
   }

    WS2812_Send(); // 发送出去，此时灯带状态：白, 黑, 红, 黑, 黑...
    // (你会发现刚才亮的红色灯珠依然亮着，完美保持了状态)


  // 启动检测：引脚内部上拉。未接入悬空读到高电平；接入按键被拉低读到低电平。
  for(int i = 0; i < 8; i++) {
      if(HAL_GPIO_ReadPin(GPIOA, (uint16_t)(1 << i)) == GPIO_PIN_RESET) {
          pa_connected_mask |= (1 << i); // 标记为已接入
      }
  }
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
    while (1)
    {
        // 从索引 3 开始清空 14 个按键字节。保留 [0]Report ID, [1]Modifier, [2]Reserved
        memset(&hid_report[3], 0, 14);
        uint8_t key_index = 3;

        // 1. 扫描 PA0-PA7 (检测到高电平触发)
        uint16_t pa_state = GPIOA->IDR & 0x00FF;
        for(int i = 0; i < 8; i++) {
            if(pa_connected_mask & (1 << i)) {
                if(pa_state & (1 << i)) {
                    hid_report[key_index++] = pa_keycodes[i];
                }
            }
        }

        // 2. 扫描 GPIOB 的 6 个常规短接按钮 (读取寄存器优化版)
        uint16_t pb_state = GPIOB->IDR;
        // 如果相应的位是 0 (低电平)，说明按键被按下
        if(!(pb_state & GPIO_PIN_0))  hid_report[key_index++] = 0x26; // 9
        if(!(pb_state & GPIO_PIN_1))  hid_report[key_index++] = 0x25; // 8
        if(!(pb_state & GPIO_PIN_10)) hid_report[key_index++] = 0x20; // 3
        if(!(pb_state & GPIO_PIN_12)) hid_report[key_index++] = 0x22; // 5
        if(!(pb_state & GPIO_PIN_13)) hid_report[key_index++] = 0x23; // 6
        if(!(pb_state & GPIO_PIN_14)) hid_report[key_index++] = 0x24; // 7

        // 3. 【核心优化】使用 memcmp 检查按键状态是否发生改变
        // 只有在按下或松开按键的瞬间，才向电脑发送 USB 数据
        if (memcmp(hid_report, last_hid_report, 17) != 0)
        {
            USBD_HID_Keybaord_SendReport(&hUsbDevice, hid_report, 17);

            // 将当前状态保存为上一次状态
            memcpy(last_hid_report, hid_report, 17);
        }

        // 4. 更新灯光渐变状态
        WS2812_Update_Fades();

        // 5. 延时 1ms 控制主循环节奏，底层依然响应 1000Hz 轮询
        HAL_Delay(1);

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
  __HAL_RCC_PWR_CLK_ENABLE();
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE2);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLM = 25;
  RCC_OscInitStruct.PLL.PLLN = 336;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV4;
  RCC_OscInitStruct.PLL.PLLQ = 7;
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
}

/* USER CODE BEGIN 4 */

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
