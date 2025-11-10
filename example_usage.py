#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
设备上传模块使用示例
"""

from device_uploader import DeviceUploader, upload_file, upload_data
import json
from pathlib import Path

# ===================================================================
# 示例 1: 基本使用 - 直接配置
# ===================================================================
def example_basic_upload():
    """基本使用示例"""
    print("\n" + "="*60)
    print("示例 1: 基本使用 - 上传JSON数据")
    print("="*60)

    # 配置
    config = {
        'device_id': 'COLLAR_001',
        'api_key': 'your-api-key-here',  # 替换为实际的API密钥
    }

    # 创建上传器
    uploader = DeviceUploader(config)

    # 准备数据
    sensor_data = {
        'temperature': 25.5,
        'humidity': 60,
        'battery': 85,
        'gps': {
            'latitude': 31.2304,
            'longitude': 121.4737
        }
    }

    # 上传数据
    result = uploader.upload_data(sensor_data, data_type='json')
    print(f"上传结果: {json.dumps(result, indent=2, ensure_ascii=False)}")


# ===================================================================
# 示例 2: 从配置文件加载
# ===================================================================
def example_config_file():
    """从配置文件加载示例"""
    print("\n" + "="*60)
    print("示例 2: 从配置文件加载")
    print("="*60)

    # 检查配置文件是否存在
    config_file = Path('config.json')

    if not config_file.exists():
        print(f"配置文件 {config_file} 不存在")
        print("请复制 config.example.json 为 config.json 并填写正确的认证信息")
        return

    # 从配置文件创建上传器
    uploader = DeviceUploader.from_config_file(config_file)

    # 上传数据
    data = {
        'event': 'collar_activated',
        'message': 'Device started successfully'
    }

    result = uploader.upload_data(data, data_type='json')
    print(f"上传结果: {json.dumps(result, indent=2, ensure_ascii=False)}")


# ===================================================================
# 示例 3: 上传文件
# ===================================================================
def example_file_upload():
    """文件上传示例"""
    print("\n" + "="*60)
    print("示例 3: 上传文件")
    print("="*60)

    # 创建测试文件
    test_file = Path('test_data.txt')
    with open(test_file, 'w') as f:
        f.write("测试数据内容\n")
        f.write("Device ID: COLLAR_001\n")
        f.write("Timestamp: 2025-11-10 10:00:00\n")

    # 配置
    config = {
        'device_id': 'COLLAR_001',
        'api_key': 'your-api-key-here',
    }

    uploader = DeviceUploader(config)

    # 上传文件
    result = uploader.upload_file(
        test_file,
        additional_data={'data_type': 'sensor_log'}
    )

    print(f"上传结果: {json.dumps(result, indent=2, ensure_ascii=False)}")

    # 清理测试文件
    test_file.unlink()


# ===================================================================
# 示例 4: 上传二进制数据
# ===================================================================
def example_binary_upload():
    """二进制数据上传示例"""
    print("\n" + "="*60)
    print("示例 4: 上传二进制数据")
    print("="*60)

    config = {
        'device_id': 'COLLAR_001',
        'api_key': 'your-api-key-here',
    }

    uploader = DeviceUploader(config)

    # 模拟二进制传感器数据
    binary_data = bytes([0x01, 0x02, 0x03, 0x04, 0x05])

    result = uploader.upload_data(binary_data, data_type='binary')
    print(f"上传结果: {json.dumps(result, indent=2, ensure_ascii=False)}")


# ===================================================================
# 示例 5: 使用便捷函数
# ===================================================================
def example_convenience_functions():
    """便捷函数使用示例"""
    print("\n" + "="*60)
    print("示例 5: 使用便捷函数")
    print("="*60)

    config = {
        'device_id': 'COLLAR_001',
        'api_key': 'your-api-key-here',
    }

    # 使用便捷函数上传数据
    data = {'status': 'online', 'version': '1.0.0'}
    result = upload_data(data, config)

    print(f"上传结果: {json.dumps(result, indent=2, ensure_ascii=False)}")


# ===================================================================
# 示例 6: 错误处理
# ===================================================================
def example_error_handling():
    """错误处理示例"""
    print("\n" + "="*60)
    print("示例 6: 错误处理")
    print("="*60)

    config = {
        'device_id': 'COLLAR_001',
        # 故意不提供认证信息，演示错误处理
        'max_retries': 1,  # 减少重试次数以加快演示
    }

    uploader = DeviceUploader(config)

    data = {'test': 'error_handling'}
    result = uploader.upload_data(data, data_type='json')

    if result['success']:
        print("上传成功!")
    else:
        print(f"上传失败: {result.get('error')}")
        print("请检查:")
        print("  1. API密钥或认证令牌是否正确")
        print("  2. 设备ID是否已在服务器注册")
        print("  3. 网络连接是否正常")


# ===================================================================
# 主函数
# ===================================================================
if __name__ == "__main__":
    print("设备上传模块使用示例")
    print("="*60)

    # 运行各个示例
    # 注意: 由于需要正确的API密钥，大部分示例会失败
    # 请先配置正确的认证信息再运行

    example_basic_upload()
    # example_config_file()
    # example_file_upload()
    # example_binary_upload()
    # example_convenience_functions()
    example_error_handling()

    print("\n" + "="*60)
    print("示例运行完成")
    print("="*60)
    print("\n提示:")
    print("1. 请将 config.example.json 复制为 config.json")
    print("2. 在 config.json 中填写正确的 API 密钥或认证令牌")
    print("3. 根据需要修改 device_id 和其他配置")
    print("4. 联系服务器管理员获取认证信息")
