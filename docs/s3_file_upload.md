# S3文件分块上传功能说明

## 概述
本功能实现了将存储在文件系统中的IMU数据文件分块上传到AWS S3的功能。

## 技术细节

### 分块大小
- **最大限制**: `sl_http_client_write_chunked_data` 函数最大支持 **900字节/次**
- **实际使用**: 使用 **800字节/块** 作为缓冲区大小，留有余量保证稳定性

### 关键函数

#### 1. `presigned_url_upload_file()`
**位置**: `wifi_app/presigned_url_handler.c`

**功能**: 使用AWS S3预签名URL将文件分块上传到S3

**参数**:
- `presigned_url`: 完整的S3预签名URL (PUT方法)
- `file_path`: 要上传的文件完整路径 (例如: `/cat/root/E4897065CE619612.imu`)
- `certificate_index`: HTTPS证书索引 (通常使用1)

**返回值**:
- `SL_STATUS_OK`: 上传成功
- 其他值: 错误代码

**工作流程**:
1. 打开指定的文件，获取文件大小
2. 解析预签名URL，提取主机名、资源路径、查询参数
3. DNS解析主机名获取IP地址
4. 初始化HTTP客户端，配置HTTPS/TLS参数
5. 发送HTTP PUT请求头（包含Content-Type和Content-Length）
6. 循环读取文件并分块发送：
   - 每次最多读取800字节
   - 调用 `sl_http_client_write_chunked_data()` 发送数据块
   - 每块之间延时10ms，避免发送过快
7. 等待服务器响应
8. 清理资源并返回结果

#### 2. `test_upload_to_s3()`
**位置**: `ble_app/ble_data_parse.c`

**功能**: BLE命令处理函数，用于测试S3文件上传功能

**使用示例**:
```c
// 通过BLE发送TEST_UPLOAD_TO_S3命令触发上传
// 当前配置会上传文件: /cat/root/E4897065CE619612.imu
```

## 使用方法

### 1. 生成S3预签名URL
使用AWS SDK或CLI生成PUT类型的预签名URL:
```bash
aws s3 presign s3://catcollar-file/sensor-data/test-device/test_sensordata.imu \
  --http-method PUT \
  --expires-in 3600
```

### 2. 更新预签名URL
在 `ble_data_parse.c` 的 `test_upload_to_s3()` 函数中更新URL:
```c
const char *presigned_url = "你的预签名URL";
```

### 3. 指定要上传的文件
修改文件路径:
```c
const char *file_path = "/cat/root/你的文件名.imu";
```

### 4. 触发上传
通过BLE发送 `TEST_UPLOAD_TO_S3` 命令即可触发文件上传。

## 限制和注意事项

1. **分块大小限制**:
   - Si91x芯片的硬件限制为900字节/块
   - 实际使用800字节以确保稳定性

2. **预签名URL有效期**:
   - 确保URL未过期
   - 建议生成时设置足够的有效期

3. **文件大小**:
   - 理论上支持任意大小文件
   - 大文件会增加上传时间

4. **网络要求**:
   - 需要稳定的WiFi连接
   - 需要能够访问AWS S3服务

5. **内存使用**:
   - 栈空间使用约800字节缓冲区
   - 需确保任务栈空间足够

## 错误处理

函数会返回详细的错误码：
- `SL_STATUS_NULL_POINTER`: 参数为空
- `SL_STATUS_FAIL`: 文件操作失败或网络错误
- `SL_STATUS_TIMEOUT`: 上传超时（默认60秒）
- `SL_STATUS_INVALID_PARAMETER`: 文件为空或参数无效

## 日志输出示例

```
=== Starting File Upload to S3 ===
File path: /cat/root/E4897065CE619612.imu
File size: 2400 bytes
Parsed presigned URL successfully
Resolved IP address: 52.217.xxx.xxx
HTTP PUT request sent, starting chunked file upload...
Uploading chunk 1: 800 bytes (offset: 0/2400)
Uploading chunk 2: 800 bytes (offset: 800/2400)
Uploading chunk 3: 800 bytes (offset: 1600/2400)
All file chunks sent (2400 bytes in 3 chunks)
Waiting for server response...
=== File uploaded successfully to S3 ===
```

## 相关文件

- `wifi_app/presigned_url_handler.h` - 函数声明
- `wifi_app/presigned_url_handler.c` - 函数实现
- `ble_app/ble_data_parse.c` - 测试命令实现
- `filesystem/storage_api.c` - 文件系统接口