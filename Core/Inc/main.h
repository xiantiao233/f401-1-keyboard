/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.h
  * @brief          : Header for main.c file.
  *                   This file contains the common defines of the application.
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

/* Define to prevent recursive inclusion -------------------------------------*/
#ifndef __MAIN_H
#define __MAIN_H

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include "stm32f4xx_hal.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */

/* USER CODE END Includes */

/* Exported types ------------------------------------------------------------*/
/* USER CODE BEGIN ET */
typedef struct {
    uint8_t currR, currG, currB;     // 当前颜色
    uint8_t targetR, targetG, targetB; // 目标颜色
    uint8_t step;                    // 渐变步长
} FadeState_t;
/* USER CODE END ET */

/* Exported constants --------------------------------------------------------*/
/* USER CODE BEGIN EC */

/* USER CODE END EC */

/* Exported macro ------------------------------------------------------------*/
/* USER CODE BEGIN EM */

/* USER CODE END EM */

/* Exported functions prototypes ---------------------------------------------*/
void Error_Handler(void);

/* USER CODE BEGIN EFP */
// 声明全局变量和辅助函数
extern FadeState_t ButtonFades[8];
void WS2812_SetButtonTarget(uint8_t btn_index, uint8_t r, uint8_t g, uint8_t b, uint8_t step);
/* USER CODE END EFP */

/* Private defines -----------------------------------------------------------*/
#define button_1_Pin GPIO_PIN_0
#define button_1_GPIO_Port GPIOA
#define button_2_Pin GPIO_PIN_1
#define button_2_GPIO_Port GPIOA
#define button_3_Pin GPIO_PIN_2
#define button_3_GPIO_Port GPIOA
#define button_4_Pin GPIO_PIN_3
#define button_4_GPIO_Port GPIOA
#define button_5_Pin GPIO_PIN_4
#define button_5_GPIO_Port GPIOA
#define button_6_Pin GPIO_PIN_5
#define button_6_GPIO_Port GPIOA
#define button_7_Pin GPIO_PIN_6
#define button_7_GPIO_Port GPIOA
#define button_8_Pin GPIO_PIN_7
#define button_8_GPIO_Port GPIOA
#define ek_1_Pin GPIO_PIN_0
#define ek_1_GPIO_Port GPIOB
#define ek_2_Pin GPIO_PIN_1
#define ek_2_GPIO_Port GPIOB
#define ek_3_Pin GPIO_PIN_10
#define ek_3_GPIO_Port GPIOB
#define ek_4_Pin GPIO_PIN_12
#define ek_4_GPIO_Port GPIOB
#define ek_5_Pin GPIO_PIN_13
#define ek_5_GPIO_Port GPIOB
#define ek_6_Pin GPIO_PIN_14
#define ek_6_GPIO_Port GPIOB
#define button_led_Pin GPIO_PIN_9
#define button_led_GPIO_Port GPIOB

/* USER CODE BEGIN Private defines */

/* USER CODE END Private defines */

#ifdef __cplusplus
}
#endif

#endif /* __MAIN_H */
