/**
 * @file presigned_url_handler.h
 * @brief AWS S3 预签名URL处理器头文件
 * @description 用于解析和处理AWS S3预签名URL,支持OTA固件下载
 * @author YQ23310
 * @date 2025-10-29
 */

#ifndef PRESIGNED_URL_HANDLER_H
#define PRESIGNED_URL_HANDLER_H

#include "sl_status.h"
#include <stdint.h>
#include <stdbool.h>

// 预签名URL组件结构
typedef struct {
    char scheme[8];                    // http 或 https
    char hostname[128];                // 例如: catcollar-file.s3.amazonaws.com
    uint16_t port;                     // 端口 (80 或 443)
    char resource_path[256];           // 资源路径 (不含查询参数)
    char query_string[512];            // 完整查询字符串 (含所有签名参数)
    bool is_https;                     // 是否使用HTTPS
    uint32_t expires;                  // 过期时间戳
} presigned_url_components_t;

/**
 * @brief 解析预签名URL字符串
 * @param url 完整的预签名URL字符串
 * @param components 输出:解析后的URL组件
 * @return SL_STATUS_OK 成功, 其他值表示错误
 */
sl_status_t presigned_url_parse(const char *url, presigned_url_components_t *components);

/**
 * @brief 验证预签名URL是否过期
 * @param components URL组件(需要先调用presigned_url_parse)
 * @param current_timestamp 当前时间戳(Unix时间)
 * @return true 未过期, false 已过期
 */
bool presigned_url_is_valid(const presigned_url_components_t *components, uint32_t current_timestamp);

/**
 * @brief 从预签名URL下载OTA固件
 * @param presigned_url 完整的预签名URL
 * @param certificate_index SSL证书索引(HTTPS时使用)
 * @return SL_STATUS_OK 成功, 其他值表示错误
 */
sl_status_t presigned_url_download_firmware(const char *presigned_url, uint8_t certificate_index);

/**
 * @brief 从预签名URL下载数据(通用)
 * @param presigned_url 完整的预签名URL
 * @param buffer 接收数据的缓冲区
 * @param buffer_size 缓冲区大小
 * @param bytes_received 输出:实际接收的字节数
 * @return SL_STATUS_OK 成功, 其他值表示错误
 */
sl_status_t presigned_url_download_data(const char *presigned_url,
                                       uint8_t *buffer,
                                       uint32_t buffer_size,
                                       uint32_t *bytes_received);

/**
 * @brief 使用预签名URL上传数据到S3 (使用PUT方法)
 * @param presigned_url 完整的预签名URL (PUT类型)
 * @param data 要上传的数据
 * @param data_size 数据大小
 * @param certificate_index SSL证书索引(HTTPS时使用)
 * @return SL_STATUS_OK 成功, 其他值表示错误
 */
sl_status_t presigned_url_upload_data(const char *presigned_url,
                                     const uint8_t *data,
                                     uint32_t data_size,
                                     uint8_t certificate_index);

/**
 * @brief 调试打印URL组件
 * @param components URL组件
 */
void presigned_url_print_components(const presigned_url_components_t *components);

/**
 * @brief 使用预签名URL上传文件到S3 (分块上传)
 * @param presigned_url 完整的预签名URL (PUT类型)
 * @param file_path 要上传的文件路径 (例如: "/cat/root/E4897065CE619612.imu")
 * @param certificate_index SSL证书索引(HTTPS时使用)
 * @return SL_STATUS_OK 成功, 其他值表示错误
 * @note 该函数会将文件分成最大800字节的块进行上传
 */
sl_status_t presigned_url_upload_file(const char *presigned_url,
                                     const char *file_path,
                                     uint8_t certificate_index);

/**
 * @brief 将IMU二进制文件转换为CSV格式并上传到S3
 * @param presigned_url 完整的预签名URL (PUT类型)
 * @param binary_file_path 二进制IMU文件路径 (例如: "/cat/root/xxx.imu")
 * @param certificate_index SSL证书索引(HTTPS时使用)
 * @return SL_STATUS_OK 成功, 其他值表示错误
 * @note 该函数会边读取边转换边上传,无需额外大内存缓冲区
 */
sl_status_t presigned_url_upload_imu_as_csv(const char *presigned_url,
                                            const char *binary_file_path,
                                            uint8_t certificate_index);

#endif // PRESIGNED_URL_HANDLER_H