#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
设备数据上传模块
支持将设备数据上传到服务器 https://catcollar.intretech.com/DeviceFile/Upload
"""

import requests
import json
import logging
import time
from datetime import datetime
from typing import Dict, Optional, Union, Any
from pathlib import Path
import hashlib


class DeviceUploader:
    """设备数据上传器"""

    def __init__(self, config: Optional[Dict[str, Any]] = None):
        """
        初始化上传器

        Args:
            config: 配置字典，包含以下键：
                - server_url: 服务器地址
                - device_id: 设备ID
                - api_key: API密钥（可选）
                - auth_token: 认证令牌（可选）
                - timeout: 请求超时时间（秒）
                - max_retries: 最大重试次数
                - retry_delay: 重试延迟（秒）
        """
        self.config = config or {}

        # 服务器配置
        self.server_url = self.config.get(
            'server_url',
            'https://catcollar.intretech.com/DeviceFile/Upload'
        )
        self.device_id = self.config.get('device_id', 'UNKNOWN_DEVICE')
        self.api_key = self.config.get('api_key')
        self.auth_token = self.config.get('auth_token')

        # 请求配置
        self.timeout = self.config.get('timeout', 30)
        self.max_retries = self.config.get('max_retries', 3)
        self.retry_delay = self.config.get('retry_delay', 2)

        # 设置日志
        self.logger = logging.getLogger(__name__)
        if not self.logger.handlers:
            handler = logging.StreamHandler()
            formatter = logging.Formatter(
                '%(asctime)s - %(name)s - %(levelname)s - %(message)s'
            )
            handler.setFormatter(formatter)
            self.logger.addHandler(handler)
            self.logger.setLevel(logging.INFO)

    def _build_headers(self, content_type: Optional[str] = None) -> Dict[str, str]:
        """
        构建请求头

        Args:
            content_type: 内容类型

        Returns:
            请求头字典
        """
        headers = {
            'User-Agent': f'CatCollar-Device/{self.device_id}',
            'X-Device-ID': self.device_id,
        }

        # 添加认证信息
        if self.api_key:
            headers['X-API-Key'] = self.api_key

        if self.auth_token:
            headers['Authorization'] = f'Bearer {self.auth_token}'

        if content_type:
            headers['Content-Type'] = content_type

        return headers

    def upload_file(
        self,
        file_path: Union[str, Path],
        additional_data: Optional[Dict[str, str]] = None
    ) -> Dict[str, Any]:
        """
        上传文件到服务器

        Args:
            file_path: 文件路径
            additional_data: 附加的表单数据

        Returns:
            包含上传结果的字典
        """
        file_path = Path(file_path)

        if not file_path.exists():
            raise FileNotFoundError(f"文件不存在: {file_path}")

        self.logger.info(f"准备上传文件: {file_path}")

        # 读取文件
        with open(file_path, 'rb') as f:
            file_content = f.read()

        # 计算文件哈希
        file_hash = hashlib.md5(file_content).hexdigest()

        # 准备文件上传
        files = {
            'file': (file_path.name, file_content, 'application/octet-stream')
        }

        # 准备表单数据
        data = {
            'deviceId': self.device_id,
            'timestamp': datetime.now().isoformat(),
            'fileSize': len(file_content),
            'fileHash': file_hash,
        }

        if additional_data:
            data.update(additional_data)

        # 执行上传
        return self._upload_with_retry(
            files=files,
            data=data,
            upload_type='file'
        )

    def upload_data(
        self,
        data: Union[bytes, str, Dict],
        data_type: str = 'json'
    ) -> Dict[str, Any]:
        """
        上传数据到服务器

        Args:
            data: 要上传的数据（字节、字符串或字典）
            data_type: 数据类型 ('json', 'binary', 'text')

        Returns:
            包含上传结果的字典
        """
        self.logger.info(f"准备上传数据，类型: {data_type}")

        if data_type == 'json':
            if isinstance(data, dict):
                data['deviceId'] = self.device_id
                data['timestamp'] = datetime.now().isoformat()
                payload = json.dumps(data).encode('utf-8')
                content_type = 'application/json'
            else:
                raise ValueError("JSON类型的数据必须是字典")

        elif data_type == 'text':
            if isinstance(data, str):
                payload = data.encode('utf-8')
            else:
                payload = data
            content_type = 'text/plain'

        elif data_type == 'binary':
            if isinstance(data, str):
                payload = data.encode('utf-8')
            else:
                payload = data
            content_type = 'application/octet-stream'

        else:
            raise ValueError(f"不支持的数据类型: {data_type}")

        # 执行上传
        return self._upload_with_retry(
            data=payload,
            content_type=content_type,
            upload_type='data'
        )

    def _upload_with_retry(
        self,
        files: Optional[Dict] = None,
        data: Optional[Union[bytes, Dict]] = None,
        content_type: Optional[str] = None,
        upload_type: str = 'data'
    ) -> Dict[str, Any]:
        """
        带重试机制的上传

        Args:
            files: 文件字典（用于文件上传）
            data: 数据
            content_type: 内容类型
            upload_type: 上传类型标识

        Returns:
            包含上传结果的字典
        """
        last_error = None

        for attempt in range(1, self.max_retries + 1):
            try:
                self.logger.info(
                    f"尝试上传 (第 {attempt}/{self.max_retries} 次)..."
                )

                # 构建请求头（文件上传时不设置Content-Type，让requests自动处理）
                headers = self._build_headers(
                    content_type if not files else None
                )

                # 发送请求
                if files:
                    response = requests.post(
                        self.server_url,
                        files=files,
                        data=data,
                        headers=headers,
                        timeout=self.timeout
                    )
                else:
                    response = requests.post(
                        self.server_url,
                        data=data,
                        headers=headers,
                        timeout=self.timeout
                    )

                # 记录响应
                self.logger.info(f"响应状态码: {response.status_code}")

                # 处理响应
                result = {
                    'success': response.status_code == 200,
                    'status_code': response.status_code,
                    'response_text': response.text,
                    'timestamp': datetime.now().isoformat(),
                    'device_id': self.device_id,
                    'upload_type': upload_type,
                    'attempt': attempt,
                }

                if response.status_code == 200:
                    self.logger.info("上传成功!")
                    try:
                        result['response_data'] = response.json()
                    except:
                        pass
                    return result

                elif response.status_code == 403:
                    self.logger.error("访问被拒绝 (403) - 请检查认证信息")
                    result['error'] = 'Access denied - 请检查API密钥或认证令牌'
                    return result

                elif response.status_code >= 500:
                    self.logger.warning(f"服务器错误 ({response.status_code})，准备重试...")
                    last_error = f"Server error: {response.status_code}"

                else:
                    self.logger.warning(f"上传失败，状态码: {response.status_code}")
                    result['error'] = f"Upload failed with status {response.status_code}"
                    return result

            except requests.exceptions.Timeout:
                self.logger.warning(f"请求超时，准备重试...")
                last_error = "Request timeout"

            except requests.exceptions.ConnectionError as e:
                self.logger.warning(f"连接错误: {e}，准备重试...")
                last_error = f"Connection error: {e}"

            except Exception as e:
                self.logger.error(f"上传失败: {e}")
                return {
                    'success': False,
                    'error': str(e),
                    'timestamp': datetime.now().isoformat(),
                    'device_id': self.device_id,
                    'upload_type': upload_type,
                    'attempt': attempt,
                }

            # 重试延迟
            if attempt < self.max_retries:
                delay = self.retry_delay * attempt  # 指数退避
                self.logger.info(f"等待 {delay} 秒后重试...")
                time.sleep(delay)

        # 所有重试都失败
        return {
            'success': False,
            'error': f'All {self.max_retries} attempts failed. Last error: {last_error}',
            'timestamp': datetime.now().isoformat(),
            'device_id': self.device_id,
            'upload_type': upload_type,
            'attempt': self.max_retries,
        }

    @classmethod
    def from_config_file(cls, config_path: Union[str, Path]) -> 'DeviceUploader':
        """
        从配置文件创建上传器

        Args:
            config_path: 配置文件路径（JSON格式）

        Returns:
            DeviceUploader实例
        """
        config_path = Path(config_path)

        if not config_path.exists():
            raise FileNotFoundError(f"配置文件不存在: {config_path}")

        with open(config_path, 'r', encoding='utf-8') as f:
            config = json.load(f)

        return cls(config)


# 便捷函数
def upload_file(file_path: str, config: Optional[Dict] = None) -> Dict[str, Any]:
    """
    便捷函数：上传文件

    Args:
        file_path: 文件路径
        config: 配置字典

    Returns:
        上传结果
    """
    uploader = DeviceUploader(config)
    return uploader.upload_file(file_path)


def upload_data(data: Union[bytes, str, Dict], config: Optional[Dict] = None) -> Dict[str, Any]:
    """
    便捷函数：上传数据

    Args:
        data: 要上传的数据
        config: 配置字典

    Returns:
        上传结果
    """
    uploader = DeviceUploader(config)
    return uploader.upload_data(data)


if __name__ == "__main__":
    # 示例用法
    print("设备上传模块")
    print("=" * 60)

    # 示例1: 上传JSON数据
    config = {
        'device_id': 'COLLAR_001',
        'api_key': 'your-api-key-here',  # 替换为实际的API密钥
        # 'auth_token': 'your-auth-token-here',  # 或使用认证令牌
    }

    uploader = DeviceUploader(config)

    # 上传JSON数据
    test_data = {
        'temperature': 25.5,
        'humidity': 60,
        'battery': 85,
        'gps': {
            'latitude': 31.2304,
            'longitude': 121.4737
        }
    }

    result = uploader.upload_data(test_data, data_type='json')
    print(f"上传结果: {json.dumps(result, indent=2, ensure_ascii=False)}")
