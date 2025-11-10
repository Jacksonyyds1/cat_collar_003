// Include Files
#include "sl_si91x_driver_gpio.h"
#include "sl_driver_gpio.h"
#include "sl_gpio_board.h"

#include "cmsis_os2.h"
 #include "sl_si91x_led_instances.h"
 #include "sl_si91x_led.h"
 #include "blinky.h"

#include "multi_button.h"
#include "ble_data_parse.h"
#include "app_log.h"
#include "common.h"
#include "core_cm4.h"
#include "chekr_record.h"
#include "ble_ota.h"
#include "imu_service.h"
#include <rsi_ble_apis.h>
#include "wifi_app.h"
#include "sl_wifi.h"

#include "cmsis_gcc.h"
#include "battery_monitor.h"

#ifndef HANDLE_CHECK_INTERVAL_DELAY_MS
#define HANDLE_CHECK_INTERVAL_DELAY_MS 5
#endif

// 全局状态：设备是否处于"关机"状态
static bool device_shutdown = false;

static sl_si91x_gpio_pin_config_t sl_gpio_pin_config_button1 = {
  {
    SL_SI91X_GPIO_28_PORT,
    SL_SI91X_GPIO_28_PIN
  },
  GPIO_INPUT
};

enum Button_IDs {
	btn1_id,
	// btn2_id,
};
struct Button btn1;

static void on_timer_callback(void *arg)
{
    (void)arg;
    button_ticks();
}

static void button_time_init(void)
{
    // 创建定时器属性
  	osTimerAttr_t timer_attr = { .name = "button_toggle_timer" };
	// 创建定时器
    osTimerId_t button_timer_id = osTimerNew(on_timer_callback, osTimerPeriodic, NULL, &timer_attr);

    if (button_timer_id == NULL) {
        // 定时器创建失败
        return;
    }
	// 启动定时器，周期为5个tick (5ms)
    osStatus_t status = osTimerStart(button_timer_id, HANDLE_CHECK_INTERVAL_DELAY_MS);
	if (status != osOK) {
        app_log_error("Failed to start timer! Error: %d\n", status);
        return;
    }
}

uint8_t read_button_GPIO(uint8_t button_id)
{
    uint8_t button_value = 0;
    sl_gpio_driver_get_pin(&sl_gpio_pin_config_button1.port_pin, &button_value);
	// you can share the GPIO read function with multiple Buttons
	switch(button_id)
	{
		case btn1_id:
			return button_value;
            // sl_gpio_driver_set_pin(&sl_gpio_pin_config_led1.port_pin)
		// case btn2_id:
		// 	return HAL_GPIO_ReadPin(B2_GPIO_Port, B2_Pin);
		default:
			return 0;
	}
}

void BTN1_PRESS_DOWN_Handler(void* btn)
{
    (void)btn;
	app_log_info("BTN1_PRESS_DOWN_Handler\r\n");
}

void BTN1_PRESS_UP_Handler(void* btn)
{
    (void)btn;
	app_log_info("BTN1_PRESS_UP_Handler\r\n");
}

void BTN1_PRESS_REPEAT_Handler(void* btn)
{
    (void)btn;
	app_log_info("BTN1_PRESS_REPEAT_Handler\r\n");
}

void BTN1_SINGLE_Click_Handler(void* btn)
{
    (void)btn;
    // 正常状态下单击复位重启
	app_log_info("Single click - System Reset\r\n");
	leds_play(BLUE_LED, LEDS_FAST_BLINK);
	osDelay(500); // 延迟500ms让LED闪烁可见
	NVIC_SystemReset(); // 系统复位重启
	// 注意: 重启后会在app.c中执行开机LED效果(常亮2秒->慢闪)
}

void BTN1_DOUBLE_Click_Handler(void* btn)
{
    (void)btn;

	app_log_info("Double click - Power OFF (Shutdown)\r\n");

	// 关闭所有LED
	leds_play(BLUE_LED, LEDS_OFF);

	// 断开蓝牙连接并停止广播
	app_log_info("Stopping BLE advertising and disconnecting...\r\n");
	extern rsi_ble_event_conn_status_t conn_event_to_app;

	// 如果有蓝牙连接，先断开
	if (conn_event_to_app.status == 0) {  // 0表示已连接
		int32_t ble_status = rsi_ble_disconnect((int8_t *)conn_event_to_app.dev_addr);
		if (ble_status == 0) {
			app_log_info("BLE disconnected successfully\r\n");
		} else {
			app_log_error("BLE disconnect failed: 0x%lX\r\n", ble_status);
		}
		osDelay(100);  // 等待断开完成
	}

	// 停止BLE广播
	int32_t adv_status = rsi_ble_stop_advertising();
	if (adv_status == 0) {
		app_log_info("BLE advertising stopped successfully\r\n");
	} else {
		app_log_error("BLE stop advertising failed: 0x%lX\r\n", adv_status);
	}

	// 断开WiFi连接
	app_log_info("Disconnecting WiFi...\r\n");
	if (wifi_app_get_connection_state() == WIFI_CONNECTED) {
		sl_status_t wifi_status = sl_wifi_disconnect(SL_WIFI_CLIENT_INTERFACE);
		if (wifi_status == SL_STATUS_OK) {
			app_log_info("WiFi disconnected successfully\r\n");
		} else {
			app_log_error("WiFi disconnect failed: 0x%lX\r\n", wifi_status);
		}
		osDelay(100);  // 等待断开完成
	}

	// 停止传感器数据采集
	app_log_info("Stopping sensor data collection...\r\n");
	imu_enable(IMU_ODR_0_HZ, NULL); // 关闭IMU传感器

	// 停止sensordatareadTask
	if (sensor_task_handle != NULL) {
		app_log_info("Stopping sensordatareadTask...\r\n");
		vTaskDelete(sensor_task_handle);
		sensor_task_handle = NULL;
	}

	// 停止完整的电池监控（包括低电量检测）
	app_log_info("Stopping low battery monitoring...\r\n");
	battery_stop_monitoring();

	// 启动仅充电状态监控（保留充电检测）
	app_log_info("Starting charging-only monitoring...\r\n");
	battery_start_charging_only_monitoring(5000);  // 每5秒检测一次充电状态

	app_log_info("Device shutdown. Press single click to restart.\r\n");
}

void BTN1_LONG_PRESS_START_Handler(void* btn)
{
    (void)btn;
	app_log_info("BTN1_LONG_PRESS_START_Handler\r\n");
	app_log_info("Long press - Factory Reset & System Reset\r\n");

    // 恢复出厂设置的指示灯闪烁
    leds_play(BLUE_LED, LEDS_FAST_BLINK);
    leds_play(GREEN_LED, LEDS_FAST_BLINK);

    app_log_info("Performing factory reset...\r\n");

    // 调用恢复出厂设置函数
    restore_syscfg_config();

    app_log_info("Factory reset completed, restarting system...\r\n");
    osDelay(1000); // 延迟1秒让闪烁和日志可见

    // 系统复位重启
    NVIC_SystemReset();
}


void user_button_init(void)
{
	// Initialize the LED_GREEN pin
	sl_status_t status = sl_gpio_set_configuration(sl_gpio_pin_config_button1);
	if (status != SL_STATUS_OK) {
		return;
	}

	button_init(&btn1, read_button_GPIO, 0, btn1_id);
    
    // button_attach(&btn1, PRESS_DOWN,       BTN1_PRESS_DOWN_Handler);
	// button_attach(&btn1, PRESS_UP,         BTN1_PRESS_UP_Handler);
	// button_attach(&btn1, PRESS_REPEAT,     BTN1_PRESS_REPEAT_Handler);
	button_attach(&btn1, SINGLE_CLICK,     BTN1_SINGLE_Click_Handler);
	button_attach(&btn1, DOUBLE_CLICK,     BTN1_DOUBLE_Click_Handler);
	button_attach(&btn1, LONG_PRESS_START, BTN1_LONG_PRESS_START_Handler);
	

    button_start(&btn1);
    button_time_init();
}

bool is_device_shutdown(void)
{
    return device_shutdown;
}
