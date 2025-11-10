# 蓝牙传感器数据包格式说明

## 概述

本文档描述了猫项圈设备通过BLE传输传感器数据的数据包格式。数据包采用紧凑的二进制格式，每包包含5个传感器采样，总大小185字节，符合BLE MTU限制（230字节）。

---

## 完整数据包结构

| 字段名 | 字节偏移 | 数据类型 | 大小 | 说明 |
|--------|---------|---------|------|------|
| SOH | 0 | uint8_t | 1 byte | 包头起始字节，固定值 = 0x02 |
| record_num | 1 | uint32_t | 4 bytes | 逻辑记录号（小端序） |
| timestamp | 5 | uint64_t | 8 bytes | Unix时间戳（毫秒，小端序） |
| raw_data[0] | 13 | raw_imu_data_frame_t | 34 bytes | 第1个传感器采样 |
| raw_data[1] | 47 | raw_imu_data_frame_t | 34 bytes | 第2个传感器采样 |
| raw_data[2] | 81 | raw_imu_data_frame_t | 34 bytes | 第3个传感器采样 |
| raw_data[3] | 115 | raw_imu_data_frame_t | 34 bytes | 第4个传感器采样 |
| raw_data[4] | 149 | raw_imu_data_frame_t | 34 bytes | 第5个传感器采样 |
| CRC | 183 | uint16_t | 2 bytes | CRC16 MODBUS校验（小端序） |
| **总计** | - | - | **185 bytes** | - |

---

## 单个传感器采样帧格式 (raw_imu_data_frame_t)

每个传感器采样帧包含34字节，结构如下：

| 字段名 | 相对偏移 | 数据类型 | 大小 | 单位 | 数值范围 | 说明 |
|--------|---------|---------|------|------|---------|------|
| **加速度计 (LSM6DSV)** | | | | | | |
| ax | 0 | int16_t | 2 bytes | mg | ±16000 | X轴加速度 |
| ay | 2 | int16_t | 2 bytes | mg | ±16000 | Y轴加速度 |
| az | 4 | int16_t | 2 bytes | mg | ±16000 | Z轴加速度 |
| **陀螺仪 (LSM6DSV)** | | | | | | |
| gx | 6 | int32_t | 4 bytes | mdps | ±2000000 | X轴角速度（千分之一度/秒） |
| gy | 10 | int32_t | 4 bytes | mdps | ±2000000 | Y轴角速度 |
| gz | 14 | int32_t | 4 bytes | mdps | ±2000000 | Z轴角速度 |
| **磁力计 (BMM350)** | | | | | | |
| mx | 18 | int16_t | 2 bytes | 0.1 μT | - | X轴磁场强度 |
| my | 20 | int16_t | 2 bytes | 0.1 μT | - | Y轴磁场强度 |
| mz | 22 | int16_t | 2 bytes | 0.1 μT | - | Z轴磁场强度 |
| **红外温度传感器 (MLX90632)** | | | | | | |
| temp_object | 24 | int16_t | 2 bytes | 0.01°C | - | 物体表面温度 |
| temp_ambient | 26 | int16_t | 2 bytes | 0.01°C | - | 环境温度 |
| **气压传感器 (SPA06)** | | | | | | |
| pressure | 28 | int32_t | 4 bytes | 0.1 Pa | - | 大气压强 |
| **保留字段** | | | | | | |
| reserved | 32 | int16_t | 2 bytes | - | - | 预留，供未来扩展使用 |
| **小计** | - | - | **34 bytes** | - | - | - |

---

## 数据示例

### 示例1：原始十六进制数据包（部分）

```
02                          // SOH
01 00 00 00                 // record_num = 1
E8 03 00 00 00 00 00 00     // timestamp = 1000 ms
92 00                       // ax = 146 mg
31 FE                       // ay = -455 mg (补码)
12 00                       // az = 18 mg
48 B2 00 00                 // gx = 45640 mdps
2D 3A 00 00                 // gy = 14893 mdps
1F 02 00 00                 // gz = 543 mdps
25 01                       // mx = 293 (0.1 μT)
6E FE                       // my = -402 (补码)
9A FE                       // mz = -362 (补码)
AA 0A                       // temp_object = 2730 (27.30°C)
97 0B                       // temp_ambient = 2967 (29.67°C)
4F 6E 0F 00                 // pressure = 1011327 (101.13 kPa)
00 00                       // reserved
... (4个更多的采样帧)
XX XX                       // CRC16
```

### 示例2：解析后的JSON格式（第1个采样）

```json
{
  "soh": 2,
  "record_num": 1,
  "timestamp": 1000,
  "samples": [
    {
      "accelerometer": {
        "ax": 146,      // mg
        "ay": -455,     // mg
        "az": 18        // mg
      },
      "gyro": {
        "gx": 45640,    // mdps (45.64 度/秒)
        "gy": 14893,    // mdps (14.893 度/秒)
        "gz": 543       // mdps (0.543 度/秒)
      },
      "magnetic_field": {
        "mx": 293,      // 0.1 μT (29.3 μT)
        "my": -402,     // 0.1 μT (-40.2 μT)
        "mz": -362      // 0.1 μT (-36.2 μT)
      },
      "temperature": {
        "object": 2730,   // 0.01°C (27.30°C)
        "ambient": 2967   // 0.01°C (29.67°C)
      },
      "pressure": 1011327  // 0.1 Pa (101.13 kPa = 1011.3 mbar)
    }
    // ... 4个更多的采样
  ],
  "crc": "0xXXXX"
}
```

---

## 数据采集和传输说明

### 采集频率
- **采样率**: 60 Hz（每秒60个采样）
- **Flash存储**: 每40个采样写入一次（每667ms）
- **蓝牙传输**: 每包5个采样（每83.3ms的数据）

### 数据组织
- **物理Record**: 40个采样/record（存储在Flash中）
- **逻辑Record**: 5个采样/record（通过蓝牙传输）
- **转换关系**: 1个物理Record = 8个逻辑Record

### 时间戳计算
对于一个逻辑Record中的5个采样：
- `sample[0].timestamp = record.timestamp + 0ms`
- `sample[1].timestamp = record.timestamp + 16.67ms`
- `sample[2].timestamp = record.timestamp + 33.33ms`
- `sample[3].timestamp = record.timestamp + 50.00ms`
- `sample[4].timestamp = record.timestamp + 66.67ms`

（60Hz采样间隔 = 1000ms / 60 ≈ 16.67ms）

---

## 蓝牙通信协议

### 读取传感器数据的命令码

| 命令码 | 功能 | 说明 |
|--------|------|------|
| 0x11 | READ_REC_SESSION_DETAILS_RAW_IMU | 获取录制会话的record总数 |
| 0x12 | READ_REC_SESSION_DATA_RAW_IMU | 读取指定的逻辑record数据 |
| 0x29 | READ_RAW_DATA_CHUNK | 批量读取chunk数据 |

### 请求格式（0x12命令）

| 字段 | 大小 | 说明 |
|------|------|------|
| header | 4 bytes | 标准帧头 |
| uid[8] | 8 bytes | 会话唯一标识符 |
| reserved[3] | 3 bytes | 保留字段 |
| record_num | 2 bytes | 要读取的逻辑record号（大端序） |
| crc | 2 bytes | CRC16校验 |

### 响应格式（0x12命令）
即本文档描述的185字节数据包。

---

## CRC校验

- **算法**: CRC16 MODBUS
- **多项式**: 0x8005
- **初始值**: 0xFFFF
- **校验范围**: 从SOH到最后一个数据字节（不包括CRC本身）
- **字节序**: 小端序（LSB first）

### CRC计算示例（伪代码）

```c
uint16_t crc = 0xFFFF;
for (int i = 0; i < packet_size - 2; i++) {
    crc = crc16_modbus_update(crc, packet[i]);
}
// 将crc以小端序写入最后两个字节
packet[packet_size - 2] = crc & 0xFF;
packet[packet_size - 1] = (crc >> 8) & 0xFF;
```

---

## 单位换算参考

| 传感器 | 原始单位 | 换算公式 | 实际单位 |
|--------|---------|---------|---------|
| 加速度计 | mg | value × 0.001 | g |
| 陀螺仪 | mdps | value × 0.001 | 度/秒 |
| 磁力计 | 0.1 μT | value × 0.1 | μT（微特斯拉） |
| 温度 | 0.01°C | value × 0.01 | °C（摄氏度） |
| 气压 | 0.1 Pa | value × 0.0001 | kPa（千帕）<br>value × 0.001 | mbar（毫巴） |

### 换算示例

```
加速度: ax = 146 mg → 0.146 g → 1.43 m/s²
陀螺仪: gx = 45640 mdps → 45.64 度/秒 → 0.797 rad/s
磁力计: mx = 293 (0.1 μT) → 29.3 μT → 0.0293 mT
温度: temp_object = 2730 → 27.30°C → 300.45 K
气压: pressure = 1011327 → 101132.7 Pa → 101.13 kPa → 1011.3 mbar
```

---

## 代码参考

### 数据结构定义位置
- **raw_imu_data_frame_t**: [storage_api.h:35-51](storage_api.h#L35-L51)
- **raw_imu_record_ble_t**: [storage_api.h:63-67](storage_api.h#L63-L67)
- **完整包结构**: [chekr_record.c:383-387](chekr_record.c#L383-L387)

### 数据组包和发送位置
- **组包函数**: `read_rec_session_data_raw_imu()` - [chekr_record.c:344-409](chekr_record.c#L344-L409)
- **批量发送**: `send_read_chunk_res()` - [chekr_record.c:1049-1115](chekr_record.c#L1049-L1115)
- **BLE发送**: `write_to_central()` - [ble_app_cat.c:62-76](ble_app_cat.c#L62-L76)

---

## 注意事项

1. **字节序**: 所有多字节数据（int16_t, int32_t, uint32_t, uint64_t）均为**小端序**（Little-Endian）
2. **对齐**: 结构体使用 `__attribute__((__packed__))` 确保无填充字节
3. **有符号数**: 负数使用二进制补码表示
4. **MTU限制**: 数据包大小185字节 < BLE MTU 230字节，确保单包传输
5. **采样率**: 固定60Hz，timestamp间隔约16.67ms

---

## 版本历史

| 版本 | 日期 | 修改说明 |
|------|------|---------|
| 1.0 | 2025-01-XX | 初始版本，基于40采样存储、5采样传输方案 |

---

## 相关文档

- BLE通信协议规范
- 传感器数据手册（LSM6DSV, BMM350, MLX90632, SPA06）
- 固件代码：`sensor_data_service/chekr_record.c`
- 数据存储API：`filesystem/storage_api.h`
