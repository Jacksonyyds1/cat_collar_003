#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
高级测试 - 尝试不同的认证方式和请求头
"""

import requests
from datetime import datetime

# 服务器地址
SERVER_URL = "https://catcollar.intretech.com/DeviceFile/Upload"

def test_with_headers():
    """测试不同的请求头组合"""
    print("="*60)
    print("测试不同的请求头和认证方式")
    print("="*60)

    # 测试场景列表
    test_cases = [
        {
            "name": "带设备ID的User-Agent",
            "headers": {
                "User-Agent": "CatCollar-Device/1.0",
                "X-Device-ID": "TEST_DEVICE_001"
            }
        },
        {
            "name": "带API Key的请求头",
            "headers": {
                "X-API-Key": "test-api-key",
                "Content-Type": "multipart/form-data"
            }
        },
        {
            "name": "带Authorization Bearer Token",
            "headers": {
                "Authorization": "Bearer test-token-12345"
            }
        },
        {
            "name": "带自定义设备认证头",
            "headers": {
                "X-Device-Auth": "device-auth-token",
                "X-Device-ID": "COLLAR_001",
                "X-Device-Type": "cat-collar"
            }
        },
        {
            "name": "模拟IoT设备请求头",
            "headers": {
                "User-Agent": "ESP32/1.0",
                "X-Device-ID": "ESP32_COLLAR_001",
                "Content-Type": "application/octet-stream"
            }
        }
    ]

    for idx, test_case in enumerate(test_cases, 1):
        print(f"\n{idx}. {test_case['name']}")
        print(f"   请求头: {test_case['headers']}")

        try:
            # 创建测试数据
            test_data = b"Test device data"

            response = requests.post(
                SERVER_URL,
                data=test_data,
                headers=test_case['headers'],
                timeout=10
            )

            print(f"   状态码: {response.status_code}")
            print(f"   响应内容: {response.text[:200]}")

            if response.status_code != 403:
                print("   ✓ 成功! 找到可用的请求头配置")
                print(f"   完整响应: {response.text}")
                return test_case['headers']

        except Exception as e:
            print(f"   请求失败: {e}")

    print("\n" + "="*60)
    print("所有测试都返回403，可能需要:")
    print("1. 正确的API密钥或认证令牌")
    print("2. 设备需要在服务器端预先注册")
    print("3. IP地址白名单")
    print("4. 请联系服务器管理员获取认证信息")
    print("="*60)

    return None

def test_options_method():
    """测试OPTIONS方法，查看服务器支持的请求方法"""
    print("\n测试 OPTIONS 请求...")
    try:
        response = requests.options(SERVER_URL, timeout=10)
        print(f"状态码: {response.status_code}")
        print(f"Allow 头: {response.headers.get('Allow', 'N/A')}")
        print(f"Access-Control-Allow-Methods: {response.headers.get('Access-Control-Allow-Methods', 'N/A')}")
        print(f"所有响应头: {dict(response.headers)}")
    except Exception as e:
        print(f"OPTIONS 请求失败: {e}")

if __name__ == "__main__":
    test_options_method()
    test_with_headers()
