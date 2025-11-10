#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
测试设备上传数据到服务器
"""

import requests
import json
from datetime import datetime

# 服务器地址
SERVER_URL = "https://catcollar.intretech.com/DeviceFile/Upload"

def test_server_connection():
    """测试服务器连接"""
    print("="*60)
    print("测试服务器连接")
    print("="*60)
    print(f"服务器地址: {SERVER_URL}")
    print()

    try:
        # 测试 GET 请求
        print("1. 测试 GET 请求...")
        response = requests.get(SERVER_URL, timeout=10)
        print(f"   状态码: {response.status_code}")
        print(f"   响应头: {dict(response.headers)}")
        print(f"   响应内容: {response.text[:500]}")
        print()
    except Exception as e:
        print(f"   GET 请求失败: {e}")
        print()

    try:
        # 测试 POST 请求 - 空数据
        print("2. 测试 POST 请求 (空数据)...")
        response = requests.post(SERVER_URL, timeout=10)
        print(f"   状态码: {response.status_code}")
        print(f"   响应头: {dict(response.headers)}")
        print(f"   响应内容: {response.text[:500]}")
        print()
    except Exception as e:
        print(f"   POST 请求失败: {e}")
        print()

    try:
        # 测试 POST 请求 - JSON 数据
        print("3. 测试 POST 请求 (JSON数据)...")
        test_data = {
            "deviceId": "TEST_DEVICE_001",
            "timestamp": datetime.now().isoformat(),
            "data": "test data"
        }
        response = requests.post(
            SERVER_URL,
            json=test_data,
            headers={"Content-Type": "application/json"},
            timeout=10
        )
        print(f"   状态码: {response.status_code}")
        print(f"   响应头: {dict(response.headers)}")
        print(f"   响应内容: {response.text[:500]}")
        print()
    except Exception as e:
        print(f"   POST JSON 请求失败: {e}")
        print()

    try:
        # 测试 POST 请求 - 文件上传
        print("4. 测试 POST 请求 (文件上传)...")
        # 创建一个测试文件
        test_file_content = b"Test file content for device upload"
        files = {
            'file': ('test_device_data.txt', test_file_content, 'text/plain')
        }
        data = {
            'deviceId': 'TEST_DEVICE_001',
            'timestamp': datetime.now().isoformat()
        }
        response = requests.post(
            SERVER_URL,
            files=files,
            data=data,
            timeout=10
        )
        print(f"   状态码: {response.status_code}")
        print(f"   响应头: {dict(response.headers)}")
        print(f"   响应内容: {response.text[:500]}")
        print()
    except Exception as e:
        print(f"   POST 文件上传请求失败: {e}")
        print()

    try:
        # 测试 POST 请求 - 表单数据
        print("5. 测试 POST 请求 (表单数据)...")
        form_data = {
            'deviceId': 'TEST_DEVICE_001',
            'timestamp': datetime.now().isoformat(),
            'data': 'test data value'
        }
        response = requests.post(
            SERVER_URL,
            data=form_data,
            timeout=10
        )
        print(f"   状态码: {response.status_code}")
        print(f"   响应头: {dict(response.headers)}")
        print(f"   响应内容: {response.text[:500]}")
        print()
    except Exception as e:
        print(f"   POST 表单请求失败: {e}")
        print()

if __name__ == "__main__":
    test_server_connection()
    print("="*60)
    print("测试完成")
    print("="*60)
