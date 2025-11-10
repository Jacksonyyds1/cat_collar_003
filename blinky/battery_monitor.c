/*******************************************************************************
 * @file  battery_monitor.c
 * @brief 低电量监控模块实现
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

#include "battery_monitor.h"
#include "sl_si91x_driver_gpio.h"
#include "sl_driver_gpio.h"
#include "sl_gpio_board.h"
#include "app_log.h"
#include "blinky.h"
#include "../sensor_driver/sy6105_bsp.h"
#include "cmsis_os2.h"

// 低电量状态标志
static volatile bool low_battery_flag = false;

// 充电状态标志
static volatile uint8_t charging_status = NOT_CHG;

// 定时器相关
static osTimerId_t battery_monitor_timer = NULL;
static volatile bool monitoring_active = false;
static volatile bool charging_only_mode = false;  // 仅充电监控模式（关机状态）

// 更新充电状态和LED的内部函数
static void update_charging_state(sy6105_state_t *sy6105_state)
{
  uint8_t new_charging_status = sy6105_state->CHG_STAT;

  // 检测充电状态变化
  if (new_charging_status != charging_status) {
    charging_status = new_charging_status;

    switch (charging_status) {
      case CHG_DONE:
        // 充电完成 - 蓝灯慢闪
        app_log_info(">>> CHG_DONE: LED -> Slow Blink\r\n");
        leds_play(BLUE_LED, LEDS_SLOW_BLINK);
        break;

      case PRE_CHG:
      case CC_CHG:
      case CV_CHG:
        // 充电中 - 蓝灯常亮
        app_log_info(">>> Charging: LED -> ON\r\n");
        leds_play(BLUE_LED, LEDS_ON);
        break;

      case NOT_CHG:
        // 未充电 - 根据电池状态恢复LED
        app_log_info(">>> NOT_CHG: LED -> ");
        if (low_battery_flag) {
          // 低电量状态 - 恢复低电量慢闪
          app_log_info("Low Battery Blink\r\n");
          leds_play(BLUE_LED, LEDS_LOW_BATTERY_BLINK);
        } else {
          // 正常电量 - 恢复正常慢闪
          app_log_info("Slow Blink\r\n");
          leds_play(BLUE_LED, LEDS_SLOW_BLINK);
        }
        break;

      default:
        app_log_warning(">>> Unknown CHG_STAT: %d\r\n", charging_status);
        break;
    }
  }
}

// 更新电池状态的内部函数
static void update_battery_state(sy6105_state_t *sy6105_state)
{
  // 读取BAT_LOWV状态位来判断是否低电量
  if (sy6105_state->BAT_LOWV) {
    // 检测到低电量 (BAT_LOWV位为1)
    if (!low_battery_flag) {
      low_battery_flag = true;
      app_log_warning(">>> Low battery! LED -> Low Batt Blink\r\n");
      // 触发蓝灯4秒周期慢闪效果 (低电量指示)
      leds_play(BLUE_LED, LEDS_LOW_BATTERY_BLINK);
    }
  } else {
    // 电量正常 (BAT_LOWV位为0)
    if (low_battery_flag) {
      low_battery_flag = false;
      app_log_info(">>> Battery OK\r\n");
      // 恢复蓝灯慢闪(待机状态)
      leds_play(BLUE_LED, LEDS_SLOW_BLINK);
    }
  }
}

void battery_monitor_init(void)
{
  sy_drv_status_t ret;
  sy6105_state_t sy6105_state;
  int_state0_t int_stat;

  app_log_info("Battery monitor init...\r\n");

  // 读取SY6105初始状态,通过I2C读取寄存器
  ret = sy6105_int_callback(&sy6105_state, &int_stat);
  if (ret != RET_SUCCESS) {
    app_log_error("Failed to read SY6105! Error: %d\r\n", ret);
    low_battery_flag = false; // 读取失败时默认为正常状态
  } else {
    app_log_info("SY6105: BAT_LOWV=%d, CHG_STAT=%d, VBUS_PG=%d\r\n",
                 sy6105_state.BAT_LOWV,
                 sy6105_state.CHG_STAT,
                 sy6105_state.VBUS_PG_STAT);

    // 先检测充电状态，再检测低电量状态
    update_charging_state(&sy6105_state);
    update_battery_state(&sy6105_state);
  }

  app_log_info("Battery monitor ready\r\n");
}

void battery_update_status(void)
{
  sy_drv_status_t ret;
  sy6105_state_t sy6105_state;
  int_state0_t int_stat;

  // 通过I2C读取SY6105状态寄存器
  ret = sy6105_int_callback(&sy6105_state, &int_stat);
  if (ret != RET_SUCCESS) {
    app_log_error("Failed to update battery status! Error: %d\r\n", ret);
    return;
  }

  // 打印简洁的状态信息
  app_log_info("[Battery Update] BAT_LOWV=%d, CHG_STAT=%d, VBUS_PG=%d\r\n",
               sy6105_state.BAT_LOWV,
               sy6105_state.CHG_STAT,
               sy6105_state.VBUS_PG_STAT);

  // 先更新充电状态，再更新低电量状态
  update_charging_state(&sy6105_state);
  update_battery_state(&sy6105_state);
}

void battery_update_status_silent(void)
{
  sy_drv_status_t ret;
  sy6105_state_t sy6105_state;
  int_state0_t int_stat;

  // 通过I2C读取SY6105状态寄存器
  ret = sy6105_int_callback(&sy6105_state, &int_stat);
  if (ret != RET_SUCCESS) {
    app_log_error("Failed to update battery! Error: %d\r\n", ret);
    return;
  }

  // 只更新电池状态标志，不改变LED
  if (sy6105_state.BAT_LOWV) {
    if (!low_battery_flag) {
      low_battery_flag = true;
      app_log_warning(">>> Low battery (silent)\r\n");
    }
  } else {
    if (low_battery_flag) {
      low_battery_flag = false;
      app_log_info(">>> Battery OK (silent)\r\n");
    }
  }
}

uint8_t battery_get_level(void)
{
  if (low_battery_flag) {
    return BATTERY_LEVEL_LOW;    // 低电量返回30%
  } else {
    return BATTERY_LEVEL_NORMAL; // 正常电量返回60%
  }
}

bool battery_is_low(void)
{
  return low_battery_flag;
}

bool battery_is_charging(void)
{
  return (charging_status == PRE_CHG ||
          charging_status == CC_CHG ||
          charging_status == CV_CHG);
}

uint8_t battery_get_charging_status(void)
{
  return charging_status;
}

// 定时器回调函数 - 定期检查电池状态
static void battery_monitor_timer_callback(void *argument)
{
  (void)argument; // 未使用的参数

  // 在定时器回调中更新电池状态
  battery_update_status();
}

// 仅充电状态监控回调 - 用于关机模式
static void battery_charging_only_callback(void *argument)
{
  (void)argument;

  sy_drv_status_t ret;
  sy6105_state_t sy6105_state;
  int_state0_t int_stat;

  // 只读取并更新充电状态，不更新低电量状态
  ret = sy6105_int_callback(&sy6105_state, &int_stat);
  if (ret != RET_SUCCESS) {
    app_log_error("Failed to update charging status! Error: %d\r\n", ret);
    return;
  }
   app_log_info("check charging status...\r\n");
  // 只更新充电状态
  update_charging_state(&sy6105_state);
}

void battery_start_monitoring(uint32_t interval_ms)
{
  if (monitoring_active) {
    app_log_warning("Battery monitoring already active\r\n");
    return;
  }

  app_log_info("Start battery monitoring (%lu ms)\r\n", interval_ms);

  // 创建周期性定时器
  battery_monitor_timer = osTimerNew(battery_monitor_timer_callback,
                                      osTimerPeriodic,
                                      NULL,
                                      NULL);

  if (battery_monitor_timer == NULL) {
    app_log_error("Failed to create timer!\r\n");
    return;
  }

  // 启动定时器 (CMSIS-RTOS2 使用毫秒作为单位)
  osStatus_t status = osTimerStart(battery_monitor_timer, interval_ms);

  if (status != osOK) {
    app_log_error("Failed to start timer! Status: %d\r\n", status);
    osTimerDelete(battery_monitor_timer);
    battery_monitor_timer = NULL;
    return;
  }

  monitoring_active = true;
}

void battery_stop_monitoring(void)
{
  if (!monitoring_active) {
    app_log_warning("Battery monitoring not active\r\n");
    return;
  }

  app_log_info("Stop battery monitoring\r\n");

  if (battery_monitor_timer != NULL) {
    osTimerStop(battery_monitor_timer);
    osTimerDelete(battery_monitor_timer);
    battery_monitor_timer = NULL;
  }

  monitoring_active = false;
  charging_only_mode = false;
}

void battery_start_charging_only_monitoring(uint32_t interval_ms)
{
  // 如果已经有监控在运行，先停止
  if (monitoring_active) {
    battery_stop_monitoring();
  }

  app_log_info("Start charging-only monitoring (%lu ms)\r\n", interval_ms);

  // 创建周期性定时器
  battery_monitor_timer = osTimerNew(battery_charging_only_callback,
                                      osTimerPeriodic,
                                      NULL,
                                      NULL);

  if (battery_monitor_timer == NULL) {
    app_log_error("Failed to create charging-only timer!\r\n");
    return;
  }

  // 启动定时器
  osStatus_t status = osTimerStart(battery_monitor_timer, interval_ms);

  if (status != osOK) {
    app_log_error("Failed to start charging-only timer! Status: %d\r\n", status);
    osTimerDelete(battery_monitor_timer);
    battery_monitor_timer = NULL;
    return;
  }

  monitoring_active = true;
  charging_only_mode = true;
}

void battery_print_debug_info(void)
{
  sy_drv_status_t ret;
  sy6105_state_t sy6105_state;
  int_state0_t int_stat;

  app_log_info("\r\n");
  app_log_info("========================================\r\n");
  app_log_info("    Battery Debug Information\r\n");
  app_log_info("========================================\r\n");

  // 读取SY6105状态
  ret = sy6105_int_callback(&sy6105_state, &int_stat);
  if (ret != RET_SUCCESS) {
    app_log_error("Failed to read SY6105 status! Error: %d\r\n", ret);
    app_log_info("========================================\r\n\r\n");
    return;
  }

  // 充电状态详细信息
  app_log_info("Charging Status:\r\n");
  app_log_info("  CHG_STAT       = %d ", sy6105_state.CHG_STAT);
  switch (sy6105_state.CHG_STAT) {
    case NOT_CHG:   app_log_info("(NOT_CHG - Not charging)\r\n"); break;
    case PRE_CHG:   app_log_info("(PRE_CHG - Pre-charging)\r\n"); break;
    case CC_CHG:    app_log_info("(CC_CHG - Constant Current)\r\n"); break;
    case CV_CHG:    app_log_info("(CV_CHG - Constant Voltage)\r\n"); break;
    case CHG_DONE:  app_log_info("(CHG_DONE - Charging completed!)\r\n"); break;
    default:        app_log_info("(Unknown)\r\n"); break;
  }

  // 电源和电池状态
  app_log_info("\r\nPower & Battery Status:\r\n");
  app_log_info("  VBUS_PG_STAT   = %d (%s)\r\n",
               sy6105_state.VBUS_PG_STAT,
               sy6105_state.VBUS_PG_STAT ? "Power Good" : "No Power");
  app_log_info("  BAT_LOWV       = %d (%s)\r\n",
               sy6105_state.BAT_LOWV,
               sy6105_state.BAT_LOWV ? "Low Battery!" : "Battery OK");

  // DPM状态
  app_log_info("\r\nDPM Status:\r\n");
  app_log_info("  VINDPM_STAT    = %d (%s)\r\n",
               sy6105_state.VINDPM_STAT,
               sy6105_state.VINDPM_STAT ? "In VINDPM" : "Normal");
  app_log_info("  IINDPM_STAT    = %d (%s)\r\n",
               sy6105_state.IINDPM_STAT,
               sy6105_state.IINDPM_STAT ? "In IINDPM" : "Normal");

  // 故障状态
  app_log_info("\r\nFault Status:\r\n");
  app_log_info("  NTC_COLD       = %d\r\n", sy6105_state.NTC_COLD);
  app_log_info("  NTC_HOT        = %d\r\n", sy6105_state.NTC_HOT);
  app_log_info("  VBAT_OVP       = %d\r\n", sy6105_state.VBAT_OVP);
  app_log_info("  VBUS_OVP       = %d\r\n", sy6105_state.VBUS_OVP);
  app_log_info("  SAFETY_TIMER   = %d\r\n", sy6105_state.SAFETY_TIMER);
  app_log_info("  WDT_FAULT      = %d\r\n", sy6105_state.WDT_FAULT);
  app_log_info("  TSHUT          = %d\r\n", sy6105_state.TSHUT);

  // 工作模式
  app_log_info("\r\nWork Mode:\r\n");
  app_log_info("  WORK_MODE      = %d\r\n", sy6105_state.WORK_MODE);
  app_log_info("  ULTRA_PWR_MODE = %d\r\n", sy6105_state.ULTRA_POWER_MODE);

  // 软件状态
  app_log_info("\r\nSoftware Status:\r\n");
  app_log_info("  Monitoring     = %s\r\n", monitoring_active ? "Active" : "Inactive");
  app_log_info("  Low Batt Flag  = %s\r\n", low_battery_flag ? "TRUE" : "FALSE");
  app_log_info("  Charging Flag  = %s\r\n", battery_is_charging() ? "TRUE" : "FALSE");
  app_log_info("  Battery Level  = %d%%\r\n", battery_get_level());

  app_log_info("========================================\r\n\r\n");
}
