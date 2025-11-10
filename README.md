# 猫项圈设备数据上传模块

设备数据上传模块，用于将猫项圈设备数据上传到服务器 `https://catcollar.intretech.com/DeviceFile/Upload`

## 功能特性

- ✅ 支持多种数据格式上传（JSON、二进制、文本）
- ✅ 支持文件上传
- ✅ 多种认证方式（API Key、Bearer Token）
- ✅ 自动重试机制
- ✅ 详细的日志记录
- ✅ 可配置的超时和重试参数
- ✅ 文件完整性校验（MD5）

## 项目结构

```
cat_collar_003/
├── device_uploader.py              # 核心上传模块
├── example_usage.py                # 使用示例
├── test_device_upload.py           # 基础测试脚本
├── test_device_upload_advanced.py  # 高级测试脚本
├── config.example.json             # 配置文件模板
├── requirements.txt                # Python依赖
└── README.md                       # 本文档
```

## 安装依赖

```bash
pip install -r requirements.txt
```

## 快速开始

### 1. 配置认证信息

复制配置文件模板并填写认证信息：

```bash
cp config.example.json config.json
```

编辑 `config.json`，填写实际的认证信息：

```json
{
  "server_url": "https://catcollar.intretech.com/DeviceFile/Upload",
  "device_id": "COLLAR_001",
  "api_key": "your-api-key-here",
  "timeout": 30,
  "max_retries": 3,
  "retry_delay": 2
}
```

### 2. 基本使用

#### 方式一：使用配置文件

```python
from device_uploader import DeviceUploader

# 从配置文件加载
uploader = DeviceUploader.from_config_file('config.json')

# 上传JSON数据
sensor_data = {
    'temperature': 25.5,
    'humidity': 60,
    'battery': 85,
    'gps': {
        'latitude': 31.2304,
        'longitude': 121.4737
    }
}

result = uploader.upload_data(sensor_data, data_type='json')
print(result)
```

#### 方式二：直接配置

```python
from device_uploader import DeviceUploader

# 直接传入配置
config = {
    'device_id': 'COLLAR_001',
    'api_key': 'your-api-key-here',
}

uploader = DeviceUploader(config)
result = uploader.upload_data({'status': 'online'}, data_type='json')
```

#### 方式三：使用便捷函数

```python
from device_uploader import upload_data, upload_file

# 上传数据
config = {'device_id': 'COLLAR_001', 'api_key': 'your-api-key'}
result = upload_data({'temperature': 25.5}, config)

# 上传文件
result = upload_file('data.txt', config)
```

## 详细使用示例

### 上传JSON数据

```python
from device_uploader import DeviceUploader

config = {
    'device_id': 'COLLAR_001',
    'api_key': 'your-api-key-here',
}

uploader = DeviceUploader(config)

# 传感器数据
data = {
    'temperature': 25.5,
    'humidity': 60,
    'battery': 85,
    'location': {
        'latitude': 31.2304,
        'longitude': 121.4737
    }
}

result = uploader.upload_data(data, data_type='json')

if result['success']:
    print("上传成功!")
else:
    print(f"上传失败: {result['error']}")
```

### 上传文件

```python
from device_uploader import DeviceUploader

config = {
    'device_id': 'COLLAR_001',
    'api_key': 'your-api-key-here',
}

uploader = DeviceUploader(config)

# 上传文件，可附加额外的表单数据
result = uploader.upload_file(
    'sensor_log.txt',
    additional_data={
        'data_type': 'sensor_log',
        'description': '每日传感器日志'
    }
)
```

### 上传二进制数据

```python
# 二进制传感器数据
binary_data = bytes([0x01, 0x02, 0x03, 0x04, 0x05])
result = uploader.upload_data(binary_data, data_type='binary')
```

### 上传文本数据

```python
text_data = "Device status: OK\nBattery: 85%\nTemperature: 25.5°C"
result = uploader.upload_data(text_data, data_type='text')
```

## 配置参数说明

| 参数 | 类型 | 必需 | 默认值 | 说明 |
|------|------|------|--------|------|
| `server_url` | string | 否 | `https://catcollar.intretech.com/DeviceFile/Upload` | 服务器地址 |
| `device_id` | string | 是 | `UNKNOWN_DEVICE` | 设备唯一标识符 |
| `api_key` | string | 否 | - | API密钥（与auth_token二选一） |
| `auth_token` | string | 否 | - | 认证令牌（与api_key二选一） |
| `timeout` | int | 否 | 30 | 请求超时时间（秒） |
| `max_retries` | int | 否 | 3 | 最大重试次数 |
| `retry_delay` | int | 否 | 2 | 重试延迟基数（秒，使用指数退避） |

## 返回结果格式

成功响应：

```python
{
    'success': True,
    'status_code': 200,
    'response_text': '...',
    'response_data': {...},  # 如果响应是JSON格式
    'timestamp': '2025-11-10T10:00:00',
    'device_id': 'COLLAR_001',
    'upload_type': 'data',
    'attempt': 1
}
```

失败响应：

```python
{
    'success': False,
    'status_code': 403,
    'response_text': 'Access denied',
    'error': 'Access denied - 请检查API密钥或认证令牌',
    'timestamp': '2025-11-10T10:00:00',
    'device_id': 'COLLAR_001',
    'upload_type': 'data',
    'attempt': 3
}
```

## 测试脚本

### 基础连接测试

```bash
python3 test_device_upload.py
```

该脚本会测试多种请求方式，帮助了解服务器的响应。

### 高级测试（尝试不同认证方式）

```bash
python3 test_device_upload_advanced.py
```

### 运行使用示例

```bash
python3 example_usage.py
```

## 认证说明

服务器当前返回 403 "Access denied"，需要正确的认证信息才能访问。请联系服务器管理员获取：

1. API密钥（推荐）
2. 或认证令牌（Bearer Token）
3. 确认设备ID是否需要预先注册
4. 确认IP地址是否需要加入白名单

## 错误处理

模块会自动处理以下错误：

- **网络超时**：自动重试（指数退避）
- **连接错误**：自动重试
- **5xx服务器错误**：自动重试
- **403 认证错误**：不重试，直接返回错误信息
- **其他错误**：记录错误信息并返回

## 日志配置

模块使用Python的logging模块，默认输出到控制台。可以自定义日志配置：

```python
import logging

# 获取uploader的logger
logger = logging.getLogger('device_uploader')
logger.setLevel(logging.DEBUG)

# 添加文件处理器
handler = logging.FileHandler('upload.log')
handler.setFormatter(logging.Formatter(
    '%(asctime)s - %(name)s - %(levelname)s - %(message)s'
))
logger.addHandler(handler)
```

## API参考

### DeviceUploader类

#### `__init__(config=None)`
初始化上传器

#### `upload_file(file_path, additional_data=None)`
上传文件到服务器

- `file_path`: 文件路径
- `additional_data`: 附加的表单数据（字典）
- 返回: 上传结果字典

#### `upload_data(data, data_type='json')`
上传数据到服务器

- `data`: 要上传的数据（bytes、str或dict）
- `data_type`: 数据类型（'json'、'binary'、'text'）
- 返回: 上传结果字典

#### `from_config_file(config_path)` (类方法)
从配置文件创建上传器

- `config_path`: 配置文件路径
- 返回: DeviceUploader实例

### 便捷函数

#### `upload_file(file_path, config=None)`
便捷函数：上传文件

#### `upload_data(data, config=None)`
便捷函数：上传数据

## 常见问题

### Q: 如何获取API密钥？
A: 请联系服务器管理员或查看服务器文档获取API密钥。

### Q: 为什么一直返回403错误？
A: 可能原因：
1. API密钥不正确或未配置
2. 设备ID未在服务器注册
3. IP地址不在白名单中
4. 请求格式不符合服务器要求

### Q: 如何自定义重试策略？
A: 在配置中设置 `max_retries` 和 `retry_delay` 参数。重试使用指数退避策略。

### Q: 支持什么类型的文件上传？
A: 支持任意类型的文件上传，会自动计算MD5校验和。

## 许可证

MIT License

## 联系方式

如有问题，请联系项目维护者或服务器管理员。
