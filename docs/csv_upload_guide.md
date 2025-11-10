# CSV格式上传指南

## 概述

设备支持两种格式上传IMU数据到AWS S3:
1. **二进制格式** (`presigned_url_upload_file`) - 最快,文件最小
2. **CSV格式** (`presigned_url_upload_imu_as_csv`) - 可读,Excel可打开

## 关键区别: Content-Type 必须匹配

### 问题说明

AWS S3的预签名URL在生成时会包含 `Content-Type` 参数。**上传时的 Content-Type 必须与预签名URL生成时完全一致**,否则会导致:
- ❌ 签名验证失败 (403 Forbidden)
- ❌ 文件类型错误 (浏览器无法识别)

### 两种格式的Content-Type

| 上传格式 | 函数 | Content-Type | 文件扩展名 |
|---------|------|-------------|-----------|
| 二进制 | `presigned_url_upload_file()` | `application/octet-stream` | `.imu` |
| CSV | `presigned_url_upload_imu_as_csv()` | `text/csv` | `.csv` |

## 使用步骤

### 步骤1: 生成预签名URL

根据需要的上传格式,生成对应的预签名URL:

#### 方式A: 使用Python脚本

```bash
# 运行脚本
python test_s3_presigned_url.py

# 选择选项
# 1 - 生成CSV格式URL (用于presigned_url_upload_imu_as_csv)
# 2 - 生成二进制格式URL (用于presigned_url_upload_file)
# 3 - 同时生成两种
# 4 - 测试上传
```

#### 方式B: 使用AWS SDK (Python示例)

```python
import boto3

s3_client = boto3.client('s3', region_name='us-east-1')

# CSV格式预签名URL
csv_url = s3_client.generate_presigned_url(
    'put_object',
    Params={
        'Bucket': 'your-bucket',
        'Key': 'data/file.csv',
        'ContentType': 'text/csv'  # 关键!
    },
    ExpiresIn=3600
)

# 二进制格式预签名URL
binary_url = s3_client.generate_presigned_url(
    'put_object',
    Params={
        'Bucket': 'your-bucket',
        'Key': 'data/file.imu',
        'ContentType': 'application/octet-stream'  # 关键!
    },
    ExpiresIn=3600
)
```

### 步骤2: 设备端调用

在 [ble_data_parse.c:786](../ble_app/ble_data_parse.c#L786) 中选择上传格式:

```c
// 配置上传格式
#define UPLOAD_FORMAT_BINARY 0
#define UPLOAD_FORMAT_CSV    1

uint8_t upload_format = UPLOAD_FORMAT_CSV;  // 选择CSV格式

if (upload_format == UPLOAD_FORMAT_CSV) {
    // CSV格式上传 - 需要text/csv格式的预签名URL
    status = presigned_url_upload_imu_as_csv(presigned_url, file_path, 1);
} else {
    // 二进制格式上传 - 需要application/octet-stream格式的预签名URL
    status = presigned_url_upload_file(presigned_url, file_path, 1);
}
```

## 数据格式对比

### 存储格式 (设备端)

设备录制时按 `raw_imu_record_t` 结构存储:
```
[record_num: 4字节] [timestamp: 8字节] [40个样本 × 34字节 = 1360字节]
总计: 1372字节/record
```

每40个样本共享一个timestamp,每个样本间隔约16.67ms (60Hz采样率)。

### CSV格式输出

`presigned_url_upload_imu_as_csv` 会自动转换为CSV:

```csv
timestamp,sample_count,ax,ay,az,gx,gy,gz,mx,my,mz,temp_obj,temp_amb,pressure
1699999999000,0,100,200,300,1000,2000,3000,50,60,70,2500,2300,101325
1699999999017,1,102,198,305,1005,1998,3005,51,61,69,2501,2301,101330
1699999999033,2,98,203,298,995,2005,2995,49,59,71,2499,2299,101320
...
```

**关键特性:**
- ✅ 每个样本独立一行
- ✅ 自动计算每个样本的精确时间戳
- ✅ Excel/Pandas可直接打开
- ✅ 可读性强,便于调试

### 二进制格式输出

`presigned_url_upload_file` 直接上传原始二进制文件:
- ✅ 文件最小 (1372字节/40样本)
- ✅ 上传最快 (~9秒)
- ❌ 不可读,需要解析工具

## 性能对比

| 指标 | 二进制格式 | CSV格式 |
|-----|----------|---------|
| 文件大小 | 100% | ~175% |
| 上传时间 | ~9秒 | ~15秒 |
| 可读性 | ❌ | ✅ |
| Excel兼容 | ❌ | ✅ |
| 适用场景 | 生产环境 | 开发/调试 |

## 故障排查

### 问题1: 403 Forbidden (SignatureDoesNotMatch)

**原因:** Content-Type不匹配

**解决方案:**
1. 检查预签名URL生成时的Content-Type
2. 确保设备端使用正确的上传函数:
   - CSV格式 → `presigned_url_upload_imu_as_csv()`
   - 二进制 → `presigned_url_upload_file()`

### 问题2: 文件上传成功,但浏览器无法识别

**原因:** Content-Type设置错误

**解决方案:**
- CSV文件必须使用 `text/csv`
- 二进制文件使用 `application/octet-stream`

### 问题3: CSV数据解析错误

**原因:** 之前版本的解析bug (已修复)

**解决方案:**
- 确保使用修复后的版本
- 检查日志中的record数量和sample数量是否正确

## 代码参考

### 设备端实现
- CSV转换: [presigned_url_handler.c:1093](../wifi_app/presigned_url_handler.c#L1093)
- 二进制上传: [presigned_url_handler.c:813](../wifi_app/presigned_url_handler.c#L813)
- 格式选择: [ble_data_parse.c:786](../ble_app/ble_data_parse.c#L786)

### 服务端工具
- URL生成脚本: [test_s3_presigned_url.py](../test_s3_presigned_url.py)

## 最佳实践

1. **开发阶段**: 使用CSV格式,便于调试和验证数据
2. **生产环境**: 使用二进制格式,节省带宽和时间
3. **预签名URL**:
   - 在后端统一管理,根据文件类型自动选择Content-Type
   - 设置合理的过期时间 (建议1-8小时)
4. **错误处理**: 上传失败时检查日志中的HTTP响应码

## 更新历史

- 2025-01-XX: 修复CSV解析错误,按正确的record结构读取数据
- 2025-01-XX: 更新Content-Type为text/csv,支持CSV格式上传
- 2025-10-29: 初始版本,支持二进制和CSV两种格式