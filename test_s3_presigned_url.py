#!/usr/bin/env python3
"""
测试S3预签名URL上传功能
需要安装: pip install boto3 requests
"""

import boto3
import requests
from datetime import datetime

# AWS配置
BUCKET_NAME = 'catcollar-file'
REGION = 'us-east-1'

def generate_presigned_url(object_key, expiration=28800, content_type='application/octet-stream'):
    """
    生成预签名上传URL

    Args:
        object_key: S3对象键（路径）
        expiration: 过期时间（秒）
        content_type: 内容类型（'application/octet-stream' 或 'text/csv'）

    Returns:
        预签名URL字符串
    """
    s3_client = boto3.client('s3', region_name=REGION)

    try:
        presigned_url = s3_client.generate_presigned_url(
            'put_object',
            Params={
                'Bucket': BUCKET_NAME,
                'Key': object_key,
                'ContentType': content_type,
                'ServerSideEncryption': 'AES256'
            },
            ExpiresIn=expiration,
            HttpMethod='PUT'
        )

        print(f"✅ 成功生成预签名URL")
        print(f"Content-Type: {content_type}")
        print(f"URL: {presigned_url}")
        print(f"过期时间: {expiration}秒")

        return presigned_url

    except Exception as e:
        print(f"❌ 生成预签名URL失败: {e}")
        return None

def upload_file_with_presigned_url(presigned_url, file_data, content_type='application/octet-stream'):
    """
    使用预签名URL上传文件

    Args:
        presigned_url: 预签名URL
        file_data: 要上传的文件内容（bytes）
        content_type: 内容类型（必须与预签名URL生成时一致）

    Returns:
        上传是否成功
    """
    try:
        headers = {
            'Content-Type': content_type,
            'x-amz-server-side-encryption': 'AES256'
        }

        response = requests.put(
            presigned_url,
            data=file_data,
            headers=headers
        )

        if response.status_code == 200:
            print(f"✅ 上传成功!")
            print(f"ETag: {response.headers.get('ETag')}")
            return True
        else:
            print(f"❌ 上传失败: HTTP {response.status_code}")
            print(f"响应: {response.text}")
            return False

    except Exception as e:
        print(f"❌ 上传异常: {e}")
        return False

def generate_csv_presigned_url():
    """生成CSV格式的预签名URL（用于presigned_url_upload_imu_as_csv）"""
    timestamp = datetime.now().strftime("%Y%m%d_%H%M%S")
    object_key = f"sensor-data/test-device/test_{timestamp}.csv"

    print("\n" + "=" * 60)
    print("生成CSV格式预签名URL")
    print("=" * 60)
    print(f"📁 文件路径: {object_key}")
    print(f"📋 Content-Type: text/csv")
    print()

    presigned_url = generate_presigned_url(object_key, content_type='text/csv')

    if presigned_url:
        print(f"\n✅ CSV预签名URL已生成!")
        print(f"\n💡 使用方法:")
        print(f"   在设备端调用 presigned_url_upload_imu_as_csv() 函数")
        print(f"   传入此URL即可上传CSV格式的IMU数据")
        print(f"\n🔗 完整URL:")
        print(f"{presigned_url}")
        print(f"\n📍 上传后访问:")
        print(f"https://{BUCKET_NAME}.s3.{REGION}.amazonaws.com/{object_key}")

    return presigned_url, object_key

def generate_binary_presigned_url():
    """生成二进制格式的预签名URL（用于presigned_url_upload_file）"""
    timestamp = datetime.now().strftime("%Y%m%d_%H%M%S")
    object_key = f"sensor-data/test-device/test_{timestamp}.imu"

    print("\n" + "=" * 60)
    print("生成二进制格式预签名URL")
    print("=" * 60)
    print(f"📁 文件路径: {object_key}")
    print(f"📋 Content-Type: application/octet-stream")
    print()

    presigned_url = generate_presigned_url(object_key, content_type='application/octet-stream')

    if presigned_url:
        print(f"\n✅ 二进制预签名URL已生成!")
        print(f"\n💡 使用方法:")
        print(f"   在设备端调用 presigned_url_upload_file() 函数")
        print(f"   传入此URL即可上传二进制格式的IMU数据")
        print(f"\n🔗 完整URL:")
        print(f"{presigned_url}")

    return presigned_url, object_key

def main():
    """主测试函数"""
    print("\n" + "=" * 70)
    print("           S3预签名URL生成工具 - Cat Collar项目")
    print("=" * 70)

    print("\n请选择生成的预签名URL类型:")
    print("1. CSV格式 (text/csv) - 用于 presigned_url_upload_imu_as_csv()")
    print("2. 二进制格式 (application/octet-stream) - 用于 presigned_url_upload_file()")
    print("3. 生成两种格式")
    print("4. 测试上传（使用示例数据）")

    choice = input("\n请输入选项 (1-4): ").strip()

    if choice == '1':
        generate_csv_presigned_url()
    elif choice == '2':
        generate_binary_presigned_url()
    elif choice == '3':
        generate_csv_presigned_url()
        print("\n")
        generate_binary_presigned_url()
    elif choice == '4':
        # 测试上传
        print("\n选择测试格式:")
        print("1. CSV格式")
        print("2. 二进制格式")
        test_choice = input("请输入选项 (1-2): ").strip()

        if test_choice == '1':
            presigned_url, object_key = generate_csv_presigned_url()
            test_data = "timestamp,sample_count,ax,ay,az,gx,gy,gz,mx,my,mz,temp_obj,temp_amb,pressure\n"
            test_data += "1699999999000,0,100,200,300,1000,2000,3000,50,60,70,2500,2300,101325\n"
            test_data = test_data.encode('utf-8')
            content_type = 'text/csv'
        else:
            presigned_url, object_key = generate_binary_presigned_url()
            test_data = b'\x00\x01\x02\x03' * 100  # 示例二进制数据
            content_type = 'application/octet-stream'

        if presigned_url:
            print(f"\n📦 测试数据大小: {len(test_data)} bytes")
            print(f"\n📤 开始上传测试数据...")
            success = upload_file_with_presigned_url(presigned_url, test_data, content_type)

            if success:
                print(f"\n✅ 测试上传成功!")
                print(f"文件路径: s3://{BUCKET_NAME}/{object_key}")
                print(f"\n清理命令:")
                print(f"aws s3 rm s3://{BUCKET_NAME}/{object_key}")
            else:
                print(f"\n❌ 测试上传失败")
    else:
        print("❌ 无效的选项")

    print("\n" + "=" * 70)

if __name__ == "__main__":
    main()