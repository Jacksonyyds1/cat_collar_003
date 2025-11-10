/**
 * @file presigned_url_example.c
 * @brief 预签名URL使用示例
 * @description 演示如何使用预签名URL进行OTA固件下载和数据上传
 * @author YQ23310
 * @date 2025-10-29
 */

#include "presigned_url_handler.h"
#include "app_log.h"
#include "sl_status.h"
#include <string.h>

/**
 * @brief 示例1: 使用预签名URL下载OTA固件
 *
 * 这个示例展示如何使用从服务器获取的预签名URL来下载固件
 */
void example_presigned_ota_download(void)
{
    // 假设这个预签名URL是从你的后端服务器获取的
    const char *presigned_url =
        "https://catcollar-file.s3.amazonaws.com/sensor-data/test-device/firmware.rps?"
        "AWSAccessKeyId=AKIA6ODUZCUE5KRVK7Y5&"
        "Signature=O5dR2SBv5lmyjHqvcvqXlmwlQQ8%3D&"
        "content-type=application%2Foctet-stream&"
        "x-amz-server-side-encryption=AES256&"
        "Expires=1761748123";

    app_log_info("=== Example: Presigned OTA Download ===\r\n");

    // 使用证书索引0 (如果使用HTTPS需要先加载证书)
    uint8_t certificate_index = 0;

    // 调用预签名URL固件下载函数
    sl_status_t status = presigned_url_download_firmware(presigned_url, certificate_index);

    if (status == SL_STATUS_OK) {
        app_log_info("OTA firmware download successful!\r\n");
        app_log_info("Device will reboot to apply the update...\r\n");
        // 在实际应用中,这里会重启设备
    } else {
        app_log_error("OTA firmware download failed: 0x%lX\r\n", status);
    }
}

/**
 * @brief 示例2: 解析并验证预签名URL
 *
 * 这个示例展示如何解析URL并检查其有效性
 */
void example_parse_and_validate_url(void)
{
    const char *presigned_url =
        "https://catcollar-file.s3.amazonaws.com/sensor-data/test-device/test_sensordata.imu?"
        "AWSAccessKeyId=AKIA6ODUZCUE5KRVK7Y5&"
        "Signature=O5dR2SBv5lmyjHqvcvqXlmwlQQ8%3D&"
        "content-type=application%2Foctet-stream&"
        "x-amz-server-side-encryption=AES256&"
        "Expires=1761748123";

    app_log_info("=== Example: Parse and Validate URL ===\r\n");

    // 解析URL
    presigned_url_components_t components;
    sl_status_t status = presigned_url_parse(presigned_url, &components);

    if (status != SL_STATUS_OK) {
        app_log_error("Failed to parse URL: 0x%lX\r\n", status);
        return;
    }

    // 打印解析结果
    presigned_url_print_components(&components);

    // 验证URL是否过期 (假设当前时间戳)
    uint32_t current_timestamp = 1700000000; // 需要从RTC获取实际时间
    bool is_valid = presigned_url_is_valid(&components, current_timestamp);

    if (is_valid) {
        app_log_info("URL is valid and not expired\r\n");
    } else {
        app_log_error("URL has expired\r\n");
    }
}

/**
 * @brief 示例3: 在OTA管理器中集成预签名URL
 *
 * 这个示例展示如何修改现有的OTA流程来支持预签名URL
 */
void example_integrate_with_ota_manager(void)
{
    app_log_info("=== Example: Integrate with OTA Manager ===\r\n");

    // 步骤1: 从你的后端服务器获取预签名URL
    // 这可以通过HTTP请求实现,例如:
    // GET https://your-backend.com/api/firmware/get-presigned-url?device_id=xxx

    char presigned_url[512];
    // ... 实现HTTP请求获取预签名URL的代码 ...
    // 假设获取成功,URL存储在 presigned_url 中

    // 步骤2: 使用预签名URL下载固件
    sl_status_t status = presigned_url_download_firmware(presigned_url, 0);

    if (status == SL_STATUS_OK) {
        app_log_info("Firmware update completed successfully\r\n");
    } else {
        app_log_error("Firmware update failed: 0x%lX\r\n", status);
    }
}

/**
 * @brief 示例4: HTTP方式 (无需证书)
 *
 * 如果使用HTTP而不是HTTPS,可以避免证书管理的复杂性
 */
void example_http_presigned_url(void)
{
    // 注意: 使用HTTP的预签名URL (端口80,无需证书)
    const char *presigned_url =
        "http://catcollar-file.s3.amazonaws.com/firmware/test.rps?"
        "AWSAccessKeyId=AKIA6ODUZCUE5KRVK7Y5&"
        "Signature=xxxxx&"
        "Expires=1761748123";

    app_log_info("=== Example: HTTP Presigned URL (No Certificate) ===\r\n");

    // 使用证书索引0 (HTTP时不需要证书)
    sl_status_t status = presigned_url_download_firmware(presigned_url, 0);

    if (status == SL_STATUS_OK) {
        app_log_info("HTTP OTA download successful\r\n");
    } else {
        app_log_error("HTTP OTA download failed: 0x%lX\r\n", status);
    }
}

/**
 * @brief 完整的集成流程示例
 *
 * 展示如何在实际应用中完整集成预签名URL功能
 */
sl_status_t complete_integration_example(const char *device_id)
{
    sl_status_t status;

    app_log_info("=== Complete Integration Example ===\r\n");
    app_log_info("Device ID: %s\r\n", device_id);

    // ===== 第一步: 从后端获取预签名URL =====
    // 在实际应用中,你需要实现一个HTTP客户端来请求后端API
    // 例如: GET https://your-api.com/v1/firmware/presigned-url?device_id=xxx

    char presigned_url[512];
    // TODO: 实现API调用获取预签名URL
    // status = fetch_presigned_url_from_backend(device_id, presigned_url, sizeof(presigned_url));
    // if (status != SL_STATUS_OK) {
    //     app_log_error("Failed to fetch presigned URL from backend\r\n");
    //     return status;
    // }

    // 临时使用示例URL
    const char *example_url =
        "https://catcollar-file.s3.amazonaws.com/firmware/yq-catcollar-mainboard.rps?"
        "AWSAccessKeyId=AKIA6ODUZCUE5KRVK7Y5&"
        "Signature=O5dR2SBv5lmyjHqvcvqXlmwlQQ8%3D&"
        "content-type=application%2Foctet-stream&"
        "x-amz-server-side-encryption=AES256&"
        "Expires=1761748123";

    strncpy(presigned_url, example_url, sizeof(presigned_url) - 1);
    presigned_url[sizeof(presigned_url) - 1] = '\0';

    app_log_info("Received presigned URL from backend\r\n");

    // ===== 第二步: 解析并验证URL =====
    presigned_url_components_t components;
    status = presigned_url_parse(presigned_url, &components);
    if (status != SL_STATUS_OK) {
        app_log_error("Failed to parse presigned URL\r\n");
        return status;
    }

    presigned_url_print_components(&components);

    // ===== 第三步: 验证URL未过期 =====
    // TODO: 从RTC或NTP获取当前时间戳
    // uint32_t current_time = get_current_unix_timestamp();
    // if (!presigned_url_is_valid(&components, current_time)) {
    //     app_log_error("Presigned URL has expired\r\n");
    //     return SL_STATUS_INVALID_STATE;
    // }

    // ===== 第四步: 加载SSL证书 (如果使用HTTPS) =====
    uint8_t certificate_index = 0;
    if (components.is_https) {
        app_log_info("HTTPS detected, using certificate index %d\r\n", certificate_index);
        // 证书应该在系统初始化时加载
        // 参考 wifi_ota_manager.c 中的 wifi_ota_load_certificates()
    }

    // ===== 第五步: 下载固件 =====
    app_log_info("Starting firmware download...\r\n");
    status = presigned_url_download_firmware(presigned_url, certificate_index);

    if (status != SL_STATUS_OK) {
        app_log_error("Firmware download failed: 0x%lX\r\n", status);
        return status;
    }

    app_log_info("Firmware downloaded and applied successfully\r\n");
    app_log_info("System will reboot...\r\n");

    // ===== 第六步: 重启设备 =====
    // 在实际应用中,固件更新成功后需要重启设备
    // NVIC_SystemReset();

    return SL_STATUS_OK;
}
