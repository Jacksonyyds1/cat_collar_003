# 猫项圈蓝牙录制数据协议文档

**版本**: 1.0
**日期**: 2025-01-11
**目标读者**: APP开发者

---

## 目录

1. [概述](#1-概述)
2. [通用数据格式](#2-通用数据格式)
3. [录制数据流程](#3-录制数据流程)
4. [命令详解](#4-命令详解)
5. [示例代码](#5-示例代码)
6. [故障排查](#6-故障排查)

---

## 1. 概述

### 1.1 功能说明

本协议定义了APP与猫项圈设备之间的蓝牙通信格式，用于：
- 启动/停止IMU数据录制
- 查询录制会话详情
- 读取已录制的传感器数据

### 1.2 数据存储机制

**重要概念：物理record vs 逻辑record**

| 类型 | 采样数 | 大小 | 用途 |
|------|--------|------|------|
| **物理record** | 40个采样 | 1372字节 | Flash存储（减少写入次数） |
| **逻辑record** | 5个采样 | 182字节 | 蓝牙传输（符合230字节限制） |

**转换关系**：
- 1个物理record = 8个逻辑record（40÷5=8）
- 设备在60Hz采样率下，每667ms写入1个物理record
- APP读取时会收到逻辑record（5采样/包）

---

## 2. 通用数据格式

### 2.1 数据帧结构

所有命令遵循统一的帧格式：

```
┌─────────┬──────────┬───────────┬─────────┬──────────┬──────┐
│StartByte│ FrameLen │ FrameType │   CMD   │   Data   │ CRC  │
│ 1 byte  │  1 byte  │  1 byte   │ 1 byte  │  N bytes │2bytes│
└─────────┴──────────┴───────────┴─────────┴──────────┴──────┘
```

#### 字段说明

| 字段 | 长度 | 说明 |
|------|------|------|
| **StartByte** | 1字节 | `0x01`: APP→设备<br>`0x02`: 设备→APP |
| **FrameLen** | 1字节 | 整个帧的长度（包括CRC） |
| **FrameType** | 1字节 | `0xF1`: 请求（Request）<br>`0xF2`: 响应（Report）<br>`0xF3`: 通知（Notification）<br>`0xF4`: 数据帧（Data Frame） |
| **CMD** | 1字节 | 命令码（见下表） |
| **Data** | 可变 | 命令特定数据 |
| **CRC** | 2字节 | CRC-16/MODBUS校验（大端序） |

#### 命令码列表（录制相关）

| 命令码 | 十进制 | 名称 | 说明 |
|--------|--------|------|------|
| `0x10` | 16 | START_STOP_RECORDING_SESSION | 启动/停止录制会话 |
| `0x11` | 17 | READ_REC_SESSION_DETAILS_RAW_IMU | 查询录制会话详情 |
| `0x12` | 18 | READ_REC_SESSION_DATA_RAW_IMU | 读取IMU原始数据 |

### 2.2 CRC-16校验算法

**算法**: CRC-16/MODBUS
**多项式**: 0xA001
**初始值**: 0xFFFF
**结果字节序**: 大端（Big-Endian）

**Python示例**：
```python
def crc16_modbus(data: bytes) -> int:
    crc = 0xFFFF
    for byte in data:
        crc ^= byte
        for _ in range(8):
            if crc & 0x0001:
                crc = (crc >> 1) ^ 0xA001
            else:
                crc >>= 1
    # 转换为大端字节序
    return ((crc & 0xFF) << 8) | ((crc >> 8) & 0xFF)
```

### 2.3 错误码

| 错误码 | 十六进制 | 说明 |
|--------|----------|------|
| 0x11 | ERR_NONE | 成功 |
| 0x12 | ERR_NEGATIVE_ACK | 操作失败（通用） |
| 0x13 | ERR_BAD_CHECKSUM | CRC校验失败 |
| 0x14 | ERR_LENGTH_MISMATCH | 长度不匹配 |
| 0x19 | ERR_SLAVE_DEVICE_FAILURE | 设备故障 |

---

## 3. 录制数据流程

### 3.1 完整流程图

```
APP                                设备
 │                                  │
 ├─────── 1. 同步时间 ──────────────>│ (0x06 SET_EPOCH_RTC)
 │<────── ACK + 同步状态 ────────────┤
 │                                  │
 ├─────── 2. 启动录制 ──────────────>│ (0x10 start=1 + UID)
 │<────── ACK ────────────────────┤
 │                                  │
 │                  [设备录制中...] │ 60Hz采样，每667ms写入40采样
 │                                  │
 ├─────── 3. 停止录制 ──────────────>│ (0x10 start=0 + UID)
 │<────── ACK ────────────────────┤
 │                                  │
 ├─────── 4. 查询详情 ──────────────>│ (0x11 + UID)
 │<────── record数量 ──────────────┤ (逻辑record数 = 物理record × 8)
 │                                  │
 ├─────── 5. 读取数据 ──────────────>│ (0x12 + UID + record_num)
 │<────── 5采样数据 ──────────────┤ (185字节数据包)
 │                                  │
 └───────── 重复步骤5直到读完 ───────┘
```

### 3.2 关键步骤说明

#### ① 时间同步（可选但推荐）
确保录制的时间戳准确。设备使用Unix时间戳（毫秒级）。

#### ② 启动录制
- **UID**: 8字节唯一标识符（建议使用时间戳）
- **用途**: UID作为文件名存储在Flash中（如`00000199D5D93043.imu`）

#### ③ 停止录制
使用相同的UID停止录制。

#### ④ 查询详情
- 返回的**record数量是逻辑record**（5采样/包）
- 如果文件有18个物理record → 返回144个逻辑record（18×8=144）

#### ⑤ 读取数据
- 从record_num=0开始，逐个读取
- 每次返回185字节（1SOH + 182数据 + 2CRC）

---

## 4. 命令详解

### 4.1 启动/停止录制 (0x10)

#### 请求格式（15字节）

```
Field         │ Offset │ Length │ Value
──────────────┼────────┼────────┼──────────
StartByte     │   0    │   1    │ 0x01
FrameLen      │   1    │   1    │ 0x0F (15)
FrameType     │   2    │   1    │ 0xF1 (REQUEST)
CMD           │   3    │   1    │ 0x10
start_stop    │   4    │   1    │ 0x01=开始, 0x00=停止
UID[8]        │   5    │   8    │ 唯一标识符（时间戳）
CRC16         │  13    │   2    │ CRC校验（大端）
```

#### 响应格式（7字节）

```
Field         │ Offset │ Length │ Value
──────────────┼────────┼────────┼──────────
StartByte     │   0    │   1    │ 0x02
FrameLen      │   1    │   1    │ 0x07
FrameType     │   2    │   1    │ 0xF2 (REPORT)
CMD           │   3    │   1    │ 0x10
ACK           │   4    │   1    │ 0x11=成功, 0x19=失败
Reserved      │   5    │   1    │ 0x00
CRC16         │   6    │   2    │ CRC校验（大端）
```

#### 示例

**启动录制**（60Hz采样率）：
```
发送: 01 0F F1 10 01 00 00 01 99 D5 D9 5B B1 XX XX
      └─┘ └─┘ └─┘ └─┘ └─┘ └────────────────────┘ └──┘
       │   │   │   │   │           UID           CRC
     0x01 15 REQ CMD 开始

接收: 02 07 F2 10 11 00 XX XX
      └─┘ └─┘ └─┘ └─┘ └─┘ └─┘ └──┘
       │   7  RPT CMD 成功 保留 CRC
     0x02
```

---

### 4.2 查询录制详情 (0x11)

#### 请求格式（15字节）

```
Field         │ Offset │ Length │ Value
──────────────┼────────┼────────┼──────────
StartByte     │   0    │   1    │ 0x01
FrameLen      │   1    │   1    │ 0x0F (15)
FrameType     │   2    │   1    │ 0xF1
CMD           │   3    │   1    │ 0x11
UID[8]        │   4    │   8    │ 录制会话的UID
Reserved      │  12    │   1    │ 0x00
CRC16         │  13    │   2    │ CRC校验
```

#### 响应格式（15字节）

```
Field         │ Offset │ Length │ Value
──────────────┼────────┼────────┼──────────
StartByte     │   0    │   1    │ 0x02
FrameLen      │   1    │   1    │ 0x0F (15)
FrameType     │   2    │   1    │ 0xF2
CMD           │   3    │   1    │ 0x11
ACK           │   4    │   1    │ 0x11=成功, 0x12=未找到
UID[8]        │   5    │   8    │ 会话UID
num_records   │  13    │   2    │ 逻辑record数量（大端）
CRC16         │  15    │   2    │ CRC校验
```

#### 示例

```
发送: 01 0F F1 11 00 00 01 99 D5 D9 5B B1 00 XX XX
接收: 02 0F F2 11 11 00 00 01 99 D5 D9 5B B1 00 90 XX XX
                           └────────────────┘ └──┘
                                 UID         144个record
                                          (18物理×8=144)
```

**注意**: `num_records` 是**逻辑record数量**（5采样/包），用于后续读取。

---

### 4.3 读取IMU数据 (0x12)

#### 请求格式（19字节）

```
Field         │ Offset │ Length │ Value
──────────────┼────────┼────────┼──────────
StartByte     │   0    │   1    │ 0x01
FrameLen      │   1    │   1    │ 0x13 (19)
FrameType     │   2    │   1    │ 0xF1
CMD           │   3    │   1    │ 0x12
UID[8]        │   4    │   8    │ 会话UID
Reserved[3]   │  12    │   3    │ 0x00 0x00 0x00
record_num    │  15    │   2    │ 逻辑record号（大端，0开始）
CRC16         │  17    │   2    │ CRC校验
```

#### 响应格式（185字节）

```
┌─────────┬──────────────┬────────────┬──────────────────┬──────┐
│   SOH   │  record_num  │ timestamp  │  raw_data[5×34]  │ CRC  │
│ 1 byte  │   4 bytes    │  8 bytes   │   170 bytes      │2bytes│
└─────────┴──────────────┴────────────┴──────────────────┴──────┘
  0x02       小端          小端          5个采样数据
```

**数据块结构（raw_data[5]）**：

每个采样34字节，包含：

```
Offset │ Field          │ Type   │ Unit        │ 说明
───────┼────────────────┼────────┼─────────────┼──────────────
 0-1   │ ax             │ int16  │ mg          │ X轴加速度
 2-3   │ ay             │ int16  │ mg          │ Y轴加速度
 4-5   │ az             │ int16  │ mg          │ Z轴加速度
 6-9   │ gx             │ int32  │ mdps        │ X轴角速度
10-13  │ gy             │ int32  │ mdps        │ Y轴角速度
14-17  │ gz             │ int32  │ mdps        │ Z轴角速度
18-19  │ mx             │ int16  │ 0.1 µT      │ X轴磁场
20-21  │ my             │ int16  │ 0.1 µT      │ Y轴磁场
22-23  │ mz             │ int16  │ 0.1 µT      │ Z轴磁场
24-25  │ temp_object    │ int16  │ 0.01°C      │ 物体温度
26-27  │ temp_ambient   │ int16  │ 0.01°C      │ 环境温度
28-31  │ pressure       │ int32  │ 0.1 Pa      │ 气压
32-33  │ reserved       │ int16  │ -           │ 保留
───────┴────────────────┴────────┴─────────────┴──────────────
总计：34字节/采样 × 5采样 = 170字节
```

#### 数据解析示例

```python
# 读取record #134的数据
request = bytes([
    0x01,              # StartByte
    0x13,              # FrameLen
    0xF1,              # FrameType (REQUEST)
    0x12,              # CMD
    # UID (8 bytes)
    0x00, 0x00, 0x01, 0x99, 0xD5, 0xD9, 0x5B, 0xB1,
    0x00, 0x00, 0x00,  # Reserved
    0x00, 0x86,        # record_num = 134 (大端)
    0xXX, 0xXX         # CRC
])

# 响应数据解析
response = bytes([...])  # 185字节

soh = response[0]                      # 0x02
record_num = int.from_bytes(response[1:5], 'little')      # 134
timestamp = int.from_bytes(response[5:13], 'little')      # 毫秒时间戳

# 解析5个采样
for i in range(5):
    offset = 13 + i * 34
    sample = response[offset:offset+34]

    ax = int.from_bytes(sample[0:2], 'little', signed=True)    # mg
    ay = int.from_bytes(sample[2:4], 'little', signed=True)
    az = int.from_bytes(sample[4:6], 'little', signed=True)
    gx = int.from_bytes(sample[6:10], 'little', signed=True)   # mdps
    gy = int.from_bytes(sample[10:14], 'little', signed=True)
    gz = int.from_bytes(sample[14:18], 'little', signed=True)
    mx = int.from_bytes(sample[18:20], 'little', signed=True)  # 0.1 µT
    my = int.from_bytes(sample[20:22], 'little', signed=True)
    mz = int.from_bytes(sample[22:24], 'little', signed=True)
    temp_obj = int.from_bytes(sample[24:26], 'little', signed=True)  # 0.01°C
    temp_amb = int.from_bytes(sample[26:28], 'little', signed=True)
    pressure = int.from_bytes(sample[28:32], 'little', signed=True)  # 0.1 Pa

    # 转换为实际单位
    accel_g = (ax / 1000, ay / 1000, az / 1000)  # g
    gyro_dps = (gx / 1000, gy / 1000, gz / 1000)  # deg/s
    mag_ut = (mx / 10, my / 10, mz / 10)  # µT
    temp_obj_c = temp_obj / 100  # °C
    temp_amb_c = temp_amb / 100
    pressure_pa = pressure / 10  # Pa
```

---

## 5. 示例代码

### 5.1 Python完整示例

```python
import struct
import time
from typing import List, Tuple

class CatCollarRecorder:
    def __init__(self, ble_device):
        self.device = ble_device

    def crc16_modbus(self, data: bytes) -> int:
        """计算CRC-16/MODBUS校验"""
        crc = 0xFFFF
        for byte in data:
            crc ^= byte
            for _ in range(8):
                if crc & 0x0001:
                    crc = (crc >> 1) ^ 0xA001
                else:
                    crc >>= 1
        # 转换为大端字节序
        return ((crc & 0xFF) << 8) | ((crc >> 8) & 0xFF)

    def build_frame(self, cmd: int, data: bytes) -> bytes:
        """构建蓝牙命令帧"""
        frame = bytes([
            0x01,  # StartByte (APP to Device)
            4 + len(data) + 2,  # FrameLen
            0xF1,  # FrameType (REQUEST)
            cmd    # CMD
        ]) + data

        crc = self.crc16_modbus(frame)
        return frame + crc.to_bytes(2, 'big')

    def start_recording(self, uid: bytes = None) -> bool:
        """启动录制会话"""
        if uid is None:
            # 使用当前时间戳作为UID
            uid = int(time.time() * 1000).to_bytes(8, 'little')

        cmd_data = bytes([0x01]) + uid  # 0x01 = start
        frame = self.build_frame(0x10, cmd_data)

        response = self.device.send_and_wait(frame)

        # 解析响应
        if response[4] == 0x11:  # ERR_NONE
            print(f"录制启动成功，UID: {uid.hex()}")
            return True
        else:
            print(f"录制启动失败，错误码: 0x{response[4]:02X}")
            return False

    def stop_recording(self, uid: bytes) -> bool:
        """停止录制会话"""
        cmd_data = bytes([0x00]) + uid  # 0x00 = stop
        frame = self.build_frame(0x10, cmd_data)

        response = self.device.send_and_wait(frame)
        return response[4] == 0x11

    def get_record_count(self, uid: bytes) -> int:
        """查询录制的record数量（逻辑record）"""
        cmd_data = uid + bytes([0x00])  # Reserved
        frame = self.build_frame(0x11, cmd_data)

        response = self.device.send_and_wait(frame)

        if response[4] != 0x11:
            raise Exception("查询失败")

        # num_records在offset 13-14（大端）
        num_records = int.from_bytes(response[13:15], 'big')
        return num_records

    def read_record(self, uid: bytes, record_num: int) -> dict:
        """读取单个record（5个采样）"""
        cmd_data = uid + bytes([0, 0, 0]) + record_num.to_bytes(2, 'big')
        frame = self.build_frame(0x12, cmd_data)

        response = self.device.send_and_wait(frame, timeout=2.0)

        # 解析响应（185字节）
        soh = response[0]
        rec_num = int.from_bytes(response[1:5], 'little')
        timestamp = int.from_bytes(response[5:13], 'little')

        samples = []
        for i in range(5):
            offset = 13 + i * 34
            sample_data = response[offset:offset+34]

            sample = {
                'ax': struct.unpack('<h', sample_data[0:2])[0],    # mg
                'ay': struct.unpack('<h', sample_data[2:4])[0],
                'az': struct.unpack('<h', sample_data[4:6])[0],
                'gx': struct.unpack('<i', sample_data[6:10])[0],   # mdps
                'gy': struct.unpack('<i', sample_data[10:14])[0],
                'gz': struct.unpack('<i', sample_data[14:18])[0],
                'mx': struct.unpack('<h', sample_data[18:20])[0],  # 0.1 µT
                'my': struct.unpack('<h', sample_data[20:22])[0],
                'mz': struct.unpack('<h', sample_data[22:24])[0],
                'temp_object': struct.unpack('<h', sample_data[24:26])[0],  # 0.01°C
                'temp_ambient': struct.unpack('<h', sample_data[26:28])[0],
                'pressure': struct.unpack('<i', sample_data[28:32])[0],     # 0.1 Pa
            }
            samples.append(sample)

        return {
            'record_num': rec_num,
            'timestamp': timestamp,
            'samples': samples
        }

    def download_all_data(self, uid: bytes) -> List[dict]:
        """下载所有录制数据"""
        total_records = self.get_record_count(uid)
        print(f"总共 {total_records} 个逻辑record（{total_records//8} 个物理record）")

        all_data = []
        for i in range(total_records):
            try:
                record = self.read_record(uid, i)
                all_data.append(record)

                if (i + 1) % 10 == 0:
                    print(f"已下载: {i+1}/{total_records}")
            except Exception as e:
                print(f"读取record {i} 失败: {e}")

        return all_data

# 使用示例
if __name__ == "__main__":
    # 假设已连接BLE设备
    device = BLEDevice()  # 你的BLE连接对象
    recorder = CatCollarRecorder(device)

    # 1. 启动录制（60秒）
    uid = recorder.start_recording()
    time.sleep(60)
    recorder.stop_recording(uid)

    # 2. 下载数据
    data = recorder.download_all_data(uid)

    # 3. 保存为CSV
    import csv
    with open('imu_data.csv', 'w', newline='') as f:
        writer = csv.writer(f)
        writer.writerow(['timestamp', 'ax', 'ay', 'az', 'gx', 'gy', 'gz',
                        'mx', 'my', 'mz', 'pressure'])

        for record in data:
            for sample in record['samples']:
                writer.writerow([
                    record['timestamp'],
                    sample['ax'], sample['ay'], sample['az'],
                    sample['gx'], sample['gy'], sample['gz'],
                    sample['mx'], sample['my'], sample['mz'],
                    sample['pressure']
                ])
```

---

## 6. 故障排查

### 6.1 常见问题

#### Q1: CRC校验失败
**原因**:
- CRC算法实现错误
- 字节序错误（CRC应为大端）

**解决**:
```python
# 正确的CRC计算
data = b'\x01\x0F\xF1\x10...'
crc = crc16_modbus(data)
crc_bytes = crc.to_bytes(2, 'big')  # 必须是大端
```

#### Q2: 查询到的record数量为0
**原因**:
- UID不匹配（设备未找到该文件）
- 录制未正常停止

**解决**:
- 确保启动和查询使用相同的UID
- 检查停止录制命令是否成功执行

#### Q3: 读取数据时超时
**原因**:
- record_num超出范围
- 设备正在执行其他任务

**解决**:
- 检查record_num < total_records
- 读取失败时重试3次

#### Q4: 数据解析异常
**原因**:
- 字节序错误（所有数据字段都是小端序，除了CRC）

**解决**:
```python
# 正确的解析方式
record_num = int.from_bytes(data[1:5], 'little')  # ✓
timestamp = int.from_bytes(data[5:13], 'little')  # ✓
crc = int.from_bytes(data[-2:], 'big')            # ✓ CRC是大端
```

### 6.2 调试建议

#### 日志格式
设备端已启用详细日志：
```
[0:03:02.725][Debug]: calling func for command: 0x12
[0:03:02.730][Debug]: (0x12)reading logical_rec[134] = physical_rec[16].sub[6]
[0:03:02.770][Debug]: /cat/00000199D5D93043.imu records: 18
----SEND---->>
02 86 00 00 00 B1 5B D9 D5 99 01 00 00 ...
```

#### 抓包工具
- **nRF Connect**: 查看原始BLE数据
- **Wireshark + Bluetooth HCI**: 完整协议分析

#### 验证步骤
1. ✅ 确认CRC计算正确
2. ✅ 验证启动/停止录制成功
3. ✅ 查询record数量 > 0
4. ✅ 读取第一个record成功
5. ✅ 批量下载全部数据

---

## 附录

### A. 完整示例数据包

**启动录制**：
```
发送: 01 0F F1 10 01 00 00 01 99 D5 D9 5B B1 16 C4
接收: 02 07 F2 10 11 00 XX XX
```

**查询详情**：
```
发送: 01 0F F1 11 00 00 01 99 D5 D9 5B B1 00 XX XX
接收: 02 0F F2 11 11 00 00 01 99 D5 D9 5B B1 00 90 XX XX
                                               ^^^^ 144个record
```

**读取record#0**：
```
发送: 01 13 F1 12 00 00 01 99 D5 D9 5B B1 00 00 00 00 00 XX XX
接收: 02 [4字节record_num] [8字节timestamp] [170字节5个采样] XX XX
      (总计185字节)
```

### B. 数据采样率说明

| 配置 | 值 |
|------|-----|
| IMU采样率 | 60 Hz |
| 物理record写入频率 | 1.5次/秒（每667ms） |
| 逻辑record传输速率 | 约22个/秒（45ms间隔） |
| 单次录制时长建议 | 1-10分钟 |

### C. 联系方式

技术支持: [你的邮箱]
文档版本: 1.0
最后更新: 2025-01-11

---

**© 2025 Cat Collar Project. All rights reserved.**
