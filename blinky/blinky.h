/***************************************************************************/ /**
 * @file
 * @brief Simple button baremetal examples functions
 *******************************************************************************
 * # License
 * <b>Copyright 2023 Silicon Laboratories Inc. www.silabs.com</b>
 *******************************************************************************
 *
 * The licensor of this software is Silicon Laboratories Inc. Your use of this
 * software is governed by the terms of Silicon Labs Master Software License
 * Agreement (MSLA) available at
 * www.silabs.com/about-us/legal/master-software-license-agreement. This
 * software is distributed to you in Source Code format and is governed by the
 * sections of the MSLA applicable to Source Code.
 *
 ******************************************************************************/

#ifndef BLINKY_H
#define BLINKY_H

#include <stdint.h>
#include <stdbool.h>

// 禁用绿灯以减少功耗 (置0禁用, 置1启用)
#define ENABLE_GREEN_LED    0

// 禁用无线核(BLE/WiFi)以测试基础功耗 (置0禁用无线核, 置1启用无线核)
// 注意: 禁用后BLE和WiFi功能都将不可用,仅用于功耗测试
#define ENABLE_WIRELESS_CORE    1

#define LED_RPT 	1
#define	LED_CYCLE(ms) ms/10

typedef enum ledTypeTag
{
    BLUE_LED,
    GREEN_LED,
}leds_type;

typedef enum LedPatternTag
{
	LEDS_OFF,
	LEDS_ON,
    LEDS_SLOW_BLINK,        // 2秒周期慢闪 (1秒亮1秒暗)
    LEDS_FAST_BLINK,        // 0.5秒周期快闪
    LEDS_ON_2S_ONESHOT,     // 常亮2秒后自动切换到慢闪(非重复模式)
    LEDS_BREATHING,         // 呼吸灯模式(暂不使用)
    LEDS_LOW_BATTERY_BLINK, // 低电量慢闪: 4秒周期 (2秒亮2秒暗)
} LedPattern_t;

typedef struct ledEntryTag
{	
	unsigned short		PioMask;	
	unsigned On		:1;	
	unsigned Time	:15;
}ledEntry_t;

typedef struct ledHeaderTag
{
	unsigned     num_entries    :8;
	unsigned     reserved       :7;
	unsigned     repeat         :1;
}ledHeader_t; 

typedef struct ledbTag
{	
	ledHeader_t  header;	
	ledEntry_t * entries;
}led_t;

/* The LEDs task data. */
typedef struct{    
	/* Current pattern being played. */    
	LedPattern_t gCurrentPattern;       
	/* Position in the sequence of playing the current pattern. */       
	unsigned short gCurrentPatternPosition;    
	/* Current repeating pattern being played */    
	LedPattern_t gRepeatingPattern;    
	/* Position in the sequence through that repeating pattern */    
	unsigned short gRepeatingPatternPosition;    
} LedState_t;

/** State of the LED */
enum led_state 
{	
	/** LED is Off */	
	LED_OFF = 0,	
	/** LED is On */	
	LED_ON,
};

///////////////////////////////////////////////////////////////
void leds_init(void);

bool leds_play(leds_type led, LedPattern_t pNewPattern);

// ///test
// extern bool toggle_timeout;

#endif // BLINK_H
