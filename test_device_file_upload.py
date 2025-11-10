#!/usr/bin/env python3
"""
测试 DeviceFile/Upload 接口
用于验证服务器的文件上传功能
"""

import requests
import time
from pathlib import Path

# 服务器配置
BASE_URL = "https://catcollar.intretech.com"
UPLOAD_ENDPOINT = "/DeviceFile/Upload"
FULL_URL = f"{BASE_URL}{UPLOAD_ENDPOINT}"

def test_upload_file(mac_address: str, file_path: str):
    """
    测试文件上传

    Args:
        mac_address: MAC地址,不带符号 (例如: "AABBCCDDEEFF")
        file_path: 要上传的文件路径
    """

    # 检查文件是否存在
    file = Path(file_path)
    if not file.exists():
        print(f"错误: 文件不存在 {file_path}")
        return

    # 准备上传数据
    timestamp = str(int(time.time() * 1000))  # 毫秒级时间戳

    # 构建multipart/form-data请求
    files = {
        'file': (file.name, open(file, 'rb'), 'application/octet-stream')
    }

    data = {
        'mac': mac_address,
        'timeStamp': timestamp,
        'fileName': file.name
    }

    print(f"=== 上传文件测试 ===")
    print(f"URL: {FULL_URL}")
    print(f"MAC: {mac_address}")
    print(f"TimeStamp: {timestamp}")
    print(f"FileName: {file.name}")
    print(f"FileSize: {file.stat().st_size} bytes")
    print(f"\n发送请求...")

    try:
        # 发送POST请求
        response = requests.post(
            FULL_URL,
            files=files,
            data=data,
            timeout=30,
            verify=True  # 验证SSL证书
        )

        # 打印响应
        print(f"\n=== 服务器响应 ===")
        print(f"状态码: {response.status_code}")
        print(f"响应头: {dict(response.headers)}")
        print(f"\n响应内容:")
        print(response.text)

        # 尝试解析JSON
        try:
            json_data = response.json()
            print(f"\n解析后的JSON:")
            import json
            print(json.dumps(json_data, indent=2, ensure_ascii=False))

            # 检查是否成功
            if json_data.get('success'):
                print(f"\n✓ 上传成功!")
                if 'data' in json_data and 'fileId' in json_data['data']:
                    print(f"  文件ID: {json_data['data']['fileId']}")
            else:
                print(f"\n✗ 上传失败: {json_data.get('message', '未知错误')}")

        except ValueError:
            print("响应不是有效的JSON格式")

    except requests.exceptions.SSLError as e:
        print(f"\n✗ SSL证书验证失败: {e}")
        print("提示: 可能需要更新根证书或使用 verify=False (不推荐)")

    except requests.exceptions.ConnectionError as e:
        print(f"\n✗ 连接失败: {e}")

    except requests.exceptions.Timeout as e:
        print(f"\n✗ 请求超时: {e}")

    except Exception as e:
        print(f"\n✗ 发生错误: {type(e).__name__}: {e}")

    finally:
        # 关闭文件
        if 'files' in locals():
            files['file'][1].close()


def create_test_file():
    """创建一个测试文件"""
    test_file = Path("test_upload.txt")
    test_file.write_text("This is a test file for upload.\nTimestamp: " + str(time.time()))
    return str(test_file)


if __name__ == "__main__":
    print("=== DeviceFile/Upload 接口测试 ===\n")

    # 创建测试文件
    test_file = create_test_file()
    print(f"创建测试文件: {test_file}\n")

    # 测试上传 (使用示例MAC地址)
    mac = "AABBCCDDEEFF"

    print("开始测试...\n")
    test_upload_file(mac, test_file)

    print("\n\n=== 测试完成 ===")
    print("提示: 如果需要测试实际的IMU文件,请修改文件路径")
    print("示例: test_upload_file('AABBCCDDEEFF', 'path/to/your/file.imu')")