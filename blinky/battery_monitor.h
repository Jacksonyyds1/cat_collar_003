/*******************************************************************************
 * @file  battery_monitor.h
 * @brief 低电量监控模块 - 监控BAT_INT引脚(GPIO_8)的低电量中断信号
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

#ifndef BATTERY_MONITOR_H
#define BATTERY_MONITOR_H

#include <stdint.h>
#include <stdbool.h>

// 电量阈值定义
#define BATTERY_LEVEL_LOW     30    // 低电量时返回30%
#define BATTERY_LEVEL_NORMAL  60    // 正常电量时返回60%

/**
 * @brief 初始化电池监控模块
 * @details 配置GPIO_8作为BAT_INT中断引脚,并启动低电量监控
 */
void battery_monitor_init(void);

/**
 * @brief 获取当前电池电量百分比
 * @return 电量百分比: 低电量返回30, 正常电量返回60
 */
uint8_t battery_get_level(void);

/**
 * @brief 检查是否处于低电量状态
 * @return true: 低电量, false: 正常电量
 */
bool battery_is_low(void);

/**
 * @brief 检查是否正在充电
 * @return true: 充电中, false: 未充电或充电完成
 */
bool battery_is_charging(void);

/**
 * @brief 获取当前充电状态
 * @return 充电状态: NOT_CHG, PRE_CHG, CC_CHG, CV_CHG, CHG_DONE
 */
uint8_t battery_get_charging_status(void);

/**
 * @brief 更新电池状态
 * @details 通过I2C读取SY6105状态并更新低电量标志和LED
 *          在需要检查电池状态时调用(如录制结束后)
 */
void battery_update_status(void);

/**
 * @brief 静默更新电池状态(不改变LED)
 * @details 通过I2C读取SY6105状态并更新低电量标志，但不改变LED状态
 *          用于录制结束时更新电池状态而不影响LED显示
 */
void battery_update_status_silent(void);

/**
 * @brief 启动电池状态实时监控
 * @details 启动一个定时器，定期检查充电状态和电池状态
 * @param interval_ms 检测间隔(毫秒)，推荐值: 1000-5000ms
 */
void battery_start_monitoring(uint32_t interval_ms);

/**
 * @brief 停止电池状态实时监控
 */
void battery_stop_monitoring(void);

/**
 * @brief 启动仅充电状态监控（关机模式）
 * @details 只监控充电状态变化，不监控低电量状态
 *          用于双击关机后保留充电检测功能
 * @param interval_ms 检测间隔(毫秒)，推荐值: 1000-5000ms
 */
void battery_start_charging_only_monitoring(uint32_t interval_ms);

/**
 * @brief 打印详细的电池和充电状态（用于调试）
 * @details 输出所有SY6105状态位的详细信息
 */
void battery_print_debug_info(void);

#endif // BATTERY_MONITOR_H