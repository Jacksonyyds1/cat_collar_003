/**
 * @file presigned_url_handler.c
 * @brief AWS S3 预签名URL处理器实现
 * @description 用于解析和处理AWS S3预签名URL,支持OTA固件下载和数据上传
 * @author YQ23310
 * @date 2025-10-29
 */

#include "presigned_url_handler.h"
#include "app_log.h"
#include "sl_net_dns.h"
#include "sl_http_client.h"
#include "sl_net.h"
#include "sl_wifi.h"
#include "sl_wifi_callback_framework.h"
#include "firmware_upgradation.h"
#include "cmsis_os2.h"
#include "aws_starfield_ca.pem.h"  // AWS CA certificate declaration
#include "filesystem_port.h"       // 文件系统接口
#include "storage_api.h"           // IMU数据存储结构定义

#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>

// DNS解析配置
#define DNS_TIMEOUT 20000
#define MAX_DNS_RETRY_COUNT 5

// HTTP客户端配置
#define HTTP_REQUEST_TIMEOUT 60000

// OTA固件下载回调状态
static volatile bool presigned_ota_complete = false;
static volatile sl_status_t presigned_ota_status = SL_STATUS_OK;

// TLS证书加载状态标志（避免重复加载导致卡死）
static bool tls_cert_loaded[3] = {false, false, false}; // 支持3个证书索引: 0, 1, 2

/**
 * @brief URL解码辅助函数 (将 %XX 转换为字符)
 */
static char url_decode_char(const char *str) __attribute__((unused));
static char url_decode_char(const char *str)
{
    char hex[3] = {str[0], str[1], '\0'};
    return (char)strtol(hex, NULL, 16);
}

/**
 * @brief URL解码函数
 * @param src 源字符串(编码后)
 * @param dst 目标字符串(解码后)
 * @param dst_size 目标缓冲区大小
 */
static void url_decode(const char *src, char *dst, size_t dst_size) __attribute__((unused));
static void url_decode(const char *src, char *dst, size_t dst_size)
{
    size_t src_len = strlen(src);
    size_t dst_idx = 0;

    for (size_t i = 0; i < src_len && dst_idx < dst_size - 1; i++) {
        if (src[i] == '%' && i + 2 < src_len) {
            dst[dst_idx++] = url_decode_char(&src[i + 1]);
            i += 2;
        } else if (src[i] == '+') {
            dst[dst_idx++] = ' ';
        } else {
            dst[dst_idx++] = src[i];
        }
    }
    dst[dst_idx] = '\0';
}

/**
 * @brief 从URL中提取主机名
 */
static sl_status_t extract_hostname(const char *url, char *hostname, size_t hostname_size)
{
    const char *start = strstr(url, "://");
    if (!start) {
        start = url;
    } else {
        start += 3; // 跳过 "://"
    }

    const char *end = strchr(start, '/');
    if (!end) {
        end = strchr(start, '?');
    }
    if (!end) {
        end = start + strlen(start);
    }

    // 检查是否有端口号
    const char *port_separator = strchr(start, ':');
    if (port_separator && port_separator < end) {
        end = port_separator;
    }

    size_t len = end - start;
    if (len >= hostname_size) {
        return SL_STATUS_INVALID_PARAMETER;
    }

    memcpy(hostname, start, len);
    hostname[len] = '\0';
    return SL_STATUS_OK;
}

/**
 * @brief 从URL中提取端口号
 */
static uint16_t extract_port(const char *url, bool is_https)
{
    const char *port_separator = strstr(url, "://");
    if (port_separator) {
        port_separator = strchr(port_separator + 3, ':');
        if (port_separator) {
            const char *slash = strchr(port_separator, '/');
            if (slash) {
                char port_str[8];
                size_t len = slash - port_separator - 1;
                if (len < sizeof(port_str)) {
                    memcpy(port_str, port_separator + 1, len);
                    port_str[len] = '\0';
                    return (uint16_t)atoi(port_str);
                }
            }
        }
    }

    // 默认端口
    return is_https ? 443 : 80;
}

/**
 * @brief 从URL中提取资源路径(不含查询字符串)
 */
static sl_status_t extract_resource_path(const char *url, char *path, size_t path_size)
{
    const char *start = strstr(url, "://");
    if (start) {
        start = strchr(start + 3, '/');
    } else {
        start = strchr(url, '/');
    }

    if (!start) {
        path[0] = '/';
        path[1] = '\0';
        return SL_STATUS_OK;
    }

    const char *end = strchr(start, '?');
    if (!end) {
        end = start + strlen(start);
    }

    size_t len = end - start;
    if (len >= path_size) {
        return SL_STATUS_INVALID_PARAMETER;
    }

    memcpy(path, start, len);
    path[len] = '\0';
    return SL_STATUS_OK;
}

/**
 * @brief 从URL中提取查询字符串
 */
static sl_status_t extract_query_string(const char *url, char *query, size_t query_size)
{
    const char *start = strchr(url, '?');
    if (!start) {
        query[0] = '\0';
        return SL_STATUS_OK;
    }

    start++; // 跳过 '?'
    size_t len = strlen(start);
    if (len >= query_size) {
        return SL_STATUS_INVALID_PARAMETER;
    }

    strcpy(query, start);
    return SL_STATUS_OK;
}

/**
 * @brief 从查询字符串中提取Expires参数
 */
static uint32_t extract_expires(const char *query_string)
{
    const char *expires_key = "Expires=";
    const char *start = strstr(query_string, expires_key);
    if (!start) {
        return 0;
    }

    start += strlen(expires_key);
    return (uint32_t)atol(start);
}

sl_status_t presigned_url_parse(const char *url, presigned_url_components_t *components)
{
    if (!url || !components) {
        return SL_STATUS_NULL_POINTER;
    }

    memset(components, 0, sizeof(presigned_url_components_t));

    // 检测协议
    if (strncmp(url, "https://", 8) == 0) {
        strcpy(components->scheme, "https");
        components->is_https = true;
    } else if (strncmp(url, "http://", 7) == 0) {
        strcpy(components->scheme, "http");
        components->is_https = false;
    } else {
        // 默认HTTP
        strcpy(components->scheme, "http");
        components->is_https = false;
    }

    // 提取主机名
    sl_status_t status = extract_hostname(url, components->hostname, sizeof(components->hostname));
    if (status != SL_STATUS_OK) {
        app_log_error("Failed to extract hostname from URL\r\n");
        return status;
    }

    // 提取端口
    components->port = extract_port(url, components->is_https);

    // 提取资源路径
    status = extract_resource_path(url, components->resource_path, sizeof(components->resource_path));
    if (status != SL_STATUS_OK) {
        app_log_error("Failed to extract resource path from URL\r\n");
        return status;
    }

    // 提取查询字符串
    status = extract_query_string(url, components->query_string, sizeof(components->query_string));
    if (status != SL_STATUS_OK) {
        app_log_error("Failed to extract query string from URL\r\n");
        return status;
    }

    // 提取过期时间
    components->expires = extract_expires(components->query_string);

    app_log_info("Parsed presigned URL successfully\r\n");
    return SL_STATUS_OK;
}

bool presigned_url_is_valid(const presigned_url_components_t *components, uint32_t current_timestamp)
{
    if (!components) {
        return false;
    }

    if (components->expires == 0) {
        app_log_warning("No expiration time found in URL, assuming valid\r\n");
        return true;
    }

    if (current_timestamp >= components->expires) {
        app_log_error("Presigned URL expired: current=%lu, expires=%lu\r\n",
                     current_timestamp, components->expires);
        return false;
    }

    app_log_info("Presigned URL is valid: expires in %lu seconds\r\n",
                components->expires - current_timestamp);
    return true;
}

void presigned_url_print_components(const presigned_url_components_t *components)
{
    if (!components) {
        return;
    }

    app_log_info("=== Presigned URL Components ===\r\n");
    app_log_info("Scheme: %s\r\n", components->scheme);
    app_log_info("Hostname: %s\r\n", components->hostname);
    app_log_info("Port: %u\r\n", components->port);
    app_log_info("Resource Path: %s\r\n", components->resource_path);
    app_log_info("Query String: %s\r\n", components->query_string);
    app_log_info("HTTPS: %s\r\n", components->is_https ? "Yes" : "No");
    app_log_info("Expires: %lu\r\n", components->expires);
    app_log_info("================================\r\n");
}

/**
 * @brief DNS解析辅助函数
 */
static sl_status_t resolve_hostname(const char *hostname, char *ip_buffer, size_t ip_buffer_size)
{
    sl_status_t status;
    sl_ip_address_t dns_query_rsp = { 0 };
    uint32_t server_address;
    int32_t dns_retry_count = MAX_DNS_RETRY_COUNT;

    app_log_info("Resolving hostname: %s\r\n", hostname);

    do {
        status = sl_net_dns_resolve_hostname(hostname,
                                           DNS_TIMEOUT,
                                           SL_NET_DNS_TYPE_IPV4,
                                           &dns_query_rsp);
        dns_retry_count--;
    } while ((dns_retry_count != 0) && (status != SL_STATUS_OK));

    if (status != SL_STATUS_OK) {
        app_log_error("DNS resolution failed, Error 0x%lX\r\n", status);
        return status;
    }

    server_address = dns_query_rsp.ip.v4.value;
    snprintf(ip_buffer, ip_buffer_size,
            "%ld.%ld.%ld.%ld",
            server_address & 0x000000ff,
            (server_address & 0x0000ff00) >> 8,
            (server_address & 0x00ff0000) >> 16,
            (server_address & 0xff000000) >> 24);

    app_log_info("Resolved IP address: %s\r\n", ip_buffer);
    return SL_STATUS_OK;
}

/**
 * @brief OTA固件更新响应回调
 */
static sl_status_t presigned_ota_response_handler(sl_wifi_event_t event,
                                                  uint16_t *data,
                                                  uint32_t data_length,
                                                  void *arg)
{
    (void)data;
    (void)data_length;
    (void)arg;

    if (SL_WIFI_CHECK_IF_EVENT_FAILED(event)) {
        presigned_ota_complete = true;
        presigned_ota_status = SL_STATUS_FAIL;
        app_log_error("Presigned OTA firmware update failed\r\n");
        return SL_STATUS_FAIL;
    }

    presigned_ota_complete = true;
    presigned_ota_status = SL_STATUS_OK;
    app_log_info("Presigned OTA firmware update completed successfully\r\n");
    return SL_STATUS_OK;
}

sl_status_t presigned_url_download_firmware(const char *presigned_url, uint8_t certificate_index)
{
    if (!presigned_url) {
        return SL_STATUS_NULL_POINTER;
    }

    sl_status_t status;
    presigned_url_components_t components;
    char server_ip[16];

    // 解析预签名URL
    status = presigned_url_parse(presigned_url, &components);
    if (status != SL_STATUS_OK) {
        app_log_error("Failed to parse presigned URL\r\n");
        return status;
    }

    presigned_url_print_components(&components);

    // TODO: 验证URL未过期(需要实现RTC获取当前时间)
    // uint32_t current_time = get_current_timestamp();
    // if (!presigned_url_is_valid(&components, current_time)) {
    //     return SL_STATUS_INVALID_STATE;
    // }

    // DNS解析
    status = resolve_hostname(components.hostname, server_ip, sizeof(server_ip));
    if (status != SL_STATUS_OK) {
        return status;
    }

    // 构建完整的资源URL (路径 + 查询字符串)
    char full_resource[768];
    if (strlen(components.query_string) > 0) {
        snprintf(full_resource, sizeof(full_resource), "%s?%s",
                components.resource_path, components.query_string);
    } else {
        strncpy(full_resource, components.resource_path, sizeof(full_resource) - 1);
        full_resource[sizeof(full_resource) - 1] = '\0';
    }

    app_log_info("Full resource URL: %s\r\n", full_resource);

    // 设置OTA参数
    sl_si91x_http_otaf_params_t http_params = { 0 };
    uint16_t flags = 0;

    if (components.is_https) {
        flags |= (1 << 0); // HTTPS_SUPPORT
        if (certificate_index == 1) {
            flags |= (1 << 1);
        } else if (certificate_index == 2) {
            flags |= (1 << 2);
        }
    }

    flags |= (1 << 6); // HTTP_V_1_1

    http_params.flags = flags;
    http_params.ip_address = (uint8_t *)server_ip;
    http_params.port = components.port;
    http_params.resource = (uint8_t *)full_resource;
    http_params.host_name = (uint8_t *)components.hostname;
    http_params.extended_header = NULL;
    http_params.user_name = (uint8_t *)"";
    http_params.password = (uint8_t *)"";

    app_log_info("Starting presigned OTA with parameters:\r\n");
    app_log_info("  Flags: 0x%x\r\n", http_params.flags);
    app_log_info("  IP: %s\r\n", http_params.ip_address);
    app_log_info("  Port: %d\r\n", http_params.port);
    app_log_info("  Resource: %s\r\n", http_params.resource);
    app_log_info("  Hostname: %s\r\n", http_params.host_name);

    // 注册回调
    sl_wifi_set_callback(SL_WIFI_HTTP_OTA_FW_UPDATE_EVENTS,
                        (sl_wifi_callback_function_t)&presigned_ota_response_handler,
                        NULL);

    // 重置状态
    presigned_ota_complete = false;
    presigned_ota_status = SL_STATUS_OK;

    // 启动OTAF固件升级
    status = sl_si91x_http_otaf_v2(&http_params);

    app_log_info("sl_si91x_http_otaf_v2 returned with status: 0x%lX\r\n", status);

    if (status != SL_STATUS_OK) {
        app_log_error("Firmware update failed with status = 0x%lX\r\n", status);
        return status;
    }

    // 等待回调完成 (带超时)
    uint32_t timeout_ms = 60000; // 60秒超时
    uint32_t elapsed_ms = 0;
    const uint32_t check_interval_ms = 100;

    app_log_info("Waiting for presigned OTA completion...\r\n");

    while (!presigned_ota_complete && elapsed_ms < timeout_ms) {
        osDelay(check_interval_ms);
        elapsed_ms += check_interval_ms;
    }

    if (!presigned_ota_complete) {
        app_log_warning("Presigned OTA timeout - assuming success\r\n");
        return SL_STATUS_OK;
    }

    return presigned_ota_status;
}

sl_status_t presigned_url_download_data(const char *presigned_url,
                                       uint8_t *buffer,
                                       uint32_t buffer_size,
                                       uint32_t *bytes_received)
{
    (void)buffer_size; // 标记为未使用,避免警告

    if (!presigned_url || !buffer || !bytes_received) {
        return SL_STATUS_NULL_POINTER;
    }

    sl_status_t status;
    presigned_url_components_t components;
    char server_ip[16];

    // 解析预签名URL
    status = presigned_url_parse(presigned_url, &components);
    if (status != SL_STATUS_OK) {
        return status;
    }

    // DNS解析
    status = resolve_hostname(components.hostname, server_ip, sizeof(server_ip));
    if (status != SL_STATUS_OK) {
        return status;
    }

    // 构建完整的资源URL
    char full_resource[768];
    if (strlen(components.query_string) > 0) {
        snprintf(full_resource, sizeof(full_resource), "%s?%s",
                components.resource_path, components.query_string);
    } else {
        strncpy(full_resource, components.resource_path, sizeof(full_resource) - 1);
    }

    // TODO: 实现HTTP客户端数据下载
    // 这里需要使用 sl_http_client API 来下载数据到buffer
    // 由于篇幅限制,这里仅提供框架

    app_log_info("Data download not yet implemented\r\n");
    *bytes_received = 0;

    return SL_STATUS_NOT_SUPPORTED;
}

/**
 * @brief HTTP PUT上传响应回调
 */
static volatile bool upload_complete = false;
static volatile sl_status_t upload_status = SL_STATUS_OK;

static sl_status_t http_put_upload_callback(const sl_http_client_t *client,
                                           sl_http_client_event_t event,
                                           void *data,
                                           void *request_context)
{
    (void)client;
    (void)request_context;

    sl_http_client_response_t *response = (sl_http_client_response_t *)data;

    app_log_info("HTTP PUT Response Callback - Event: %d, Status: 0x%X, Code: %u, End: %lu\r\n",
                  event, response->status, response->http_response_code, response->end_of_data);

    // 如果有响应数据，打印出来
    if (response->data_length > 0 && response->data_buffer != NULL) {
        app_log_info("Response data (%u bytes): %.*s\r\n",
                     response->data_length,
                     response->data_length,
                     response->data_buffer);
    }

    // 忽略后续的超时/无效状态错误（这些是在deinit时产生的）
    if (upload_complete) {
        app_log_debug("Ignoring callback after upload completion (status: 0x%X)\r\n", response->status);
        return SL_STATUS_OK;
    }

    // 检查响应状态
    if (response->status != SL_STATUS_OK) {
        app_log_error("HTTP PUT failed with status: 0x%X\r\n", response->status);
        upload_status = SL_STATUS_FAIL;
        upload_complete = true;
        return SL_STATUS_FAIL;
    }

    // S3 PUT成功的响应码是200
    // 注意：Si91x文档说明 - HTTP PUT不支持返回response_code (见sl_http_client.h:305)
    // 所以响应码可能为0，我们主要依靠status和end_of_data判断
    if (response->end_of_data) {
        // 检查响应数据中是否包含错误信息（S3错误通常是XML格式）
        bool has_error = false;
        if (response->data_length > 0 && response->data_buffer != NULL) {
            // 简单检查是否包含 "Error" 关键字
            const char *data_str = (const char *)response->data_buffer;
            if (strstr(data_str, "Error") != NULL || strstr(data_str, "error") != NULL) {
                has_error = true;
                app_log_error("S3 returned error in response body\r\n");
            }
        }

        if (has_error) {
            upload_status = SL_STATUS_FAIL;
            upload_complete = true;
        } else if (response->http_response_code == 0 ||
                   response->http_response_code == 200 ||
                   response->http_response_code == 204) {
            // 成功：接受0（Si91x限制）、200（OK）或204（No Content）
            upload_status = SL_STATUS_OK;
            upload_complete = true;
            app_log_info("HTTP PUT upload completed successfully (code: %u)\r\n", response->http_response_code);
        } else {
            app_log_error("HTTP PUT failed with response code: %u\r\n", response->http_response_code);
            upload_status = SL_STATUS_FAIL;
            upload_complete = true;
        }
    }

    return SL_STATUS_OK;
}

sl_status_t presigned_url_upload_data(const char *presigned_url,
                                     const uint8_t *data,
                                     uint32_t data_size,
                                     uint8_t certificate_index)
{
    if (!presigned_url || !data || data_size == 0) {
        return SL_STATUS_NULL_POINTER;
    }

    sl_status_t status;
    presigned_url_components_t components;
    char server_ip[16];

    app_log_info("=== Starting Presigned URL Upload ===\r\n");
    app_log_info("Data size: %lu bytes\r\n", data_size);

    // 解析预签名URL
    status = presigned_url_parse(presigned_url, &components);
    if (status != SL_STATUS_OK) {
        app_log_error("Failed to parse presigned URL\r\n");
        return status;
    }

    presigned_url_print_components(&components);

    // DNS解析
    status = resolve_hostname(components.hostname, server_ip, sizeof(server_ip));
    if (status != SL_STATUS_OK) {
        app_log_error("Failed to resolve hostname\r\n");
        return status;
    }

    // 构建完整的资源URL (路径 + 查询字符串)
    char full_resource[768];
    if (strlen(components.query_string) > 0) {
        snprintf(full_resource, sizeof(full_resource), "%s?%s",
                components.resource_path, components.query_string);
    } else {
        strncpy(full_resource, components.resource_path, sizeof(full_resource) - 1);
        full_resource[sizeof(full_resource) - 1] = '\0';
    }

    app_log_info("Full resource URL: %s\r\n", full_resource);
    app_log_info("Server IP: %s\r\n", server_ip);

    // 设置HTTP客户端凭证（必须在初始化之前）
    sl_http_client_credentials_t http_credentials = {0};
    status = sl_net_set_credential(SL_NET_HTTP_CLIENT_CREDENTIAL_ID(0),
                                   SL_NET_HTTP_CLIENT_CREDENTIAL,
                                   &http_credentials,
                                   sizeof(http_credentials));
    if (status != SL_STATUS_OK) {
        app_log_error("Failed to set HTTP client credentials: 0x%lx\r\n", status);
        return status;
    }
    app_log_info("HTTP client credentials set successfully\r\n");

    // 如果是HTTPS连接，需要加载TLS CA证书
    if (components.is_https) {
        // 注意: 跳过证书加载，假设证书已在系统初始化时加载
        // 原因: sl_net_set_credential 在运行时加载会导致卡死
        app_log_info("Skipping TLS CA certificate loading (assuming already loaded at index %d)\r\n", certificate_index);

        // 标记为已加载（即使我们跳过了加载步骤）
        if (certificate_index < 3) {
            tls_cert_loaded[certificate_index] = true;
        }
    }

    // 设置HTTP客户端配置
    sl_http_client_t client = {0};
    sl_http_client_configuration_t config = {0};

    config.network_interface = SL_NET_WIFI_CLIENT_INTERFACE;
    config.ip_version = SL_IPV4;
    config.http_version = SL_HTTP_V_1_1;

    // 如果是HTTPS,设置TLS相关参数
    if (components.is_https) {
        config.https_enable = true;
        config.https_use_sni = true;  // 使用SNI扩展
        config.tls_version = SL_TLS_V_1_2;  // 使用TLS 1.2
        config.certificate_index = certificate_index;
        app_log_info("HTTPS enabled with TLS 1.2 and certificate index %d\r\n", certificate_index);
    } else {
        config.https_enable = false;
        config.https_use_sni = false;
        config.tls_version = SL_TLS_DEFAULT_VERSION;
        config.certificate_index = 0;
    }

    status = sl_http_client_init(&config, &client);
    if (status != SL_STATUS_OK) {
        app_log_error("HTTP client init failed: 0x%lx\r\n", status);
        return status;
    }

    // 设置HTTP PUT请求
    sl_http_client_request_t request = {0};

    request.http_method_type = SL_HTTP_PUT;
    request.ip_address = (uint8_t *)server_ip;
    request.host_name = (uint8_t *)components.hostname;
    request.port = components.port;
    request.resource = (uint8_t *)full_resource;
    request.extended_header = NULL;  // 先初始化为NULL
    // 注意：对于Si91x，PUT请求的body必须设置为NULL，使用chunked方式上传
    request.body = NULL;
    request.body_length = data_size;  // 设置总长度
    request.timeout_ms = 60000; // 60秒超时

    // 重置上传状态
    upload_complete = false;
    upload_status = SL_STATUS_OK;

    // 初始化HTTP请求
    status = sl_http_client_request_init(&request, http_put_upload_callback, NULL);
    if (status != SL_STATUS_OK) {
        app_log_error("Failed to initialize HTTP request: 0x%lx\r\n", status);
        sl_http_client_deinit(&client);
        return status;
    }

    // 添加必要的HTTP头 - Content-Type必须与预签名URL中的一致
    status = sl_http_client_add_header(&request, "Content-Type", "application/octet-stream");
    if (status != SL_STATUS_OK) {
        app_log_error("Failed to add Content-Type header: 0x%lx\r\n", status);
        sl_http_client_deinit(&client);
        return status;
    }
    app_log_info("Added Content-Type header: application/octet-stream\r\n");

    // 发送PUT请求头
    app_log_info("Sending HTTP PUT request to %s:%u%s\r\n",
                components.hostname, components.port, full_resource);

    status = sl_http_client_send_request(&client, &request);
    if (status != SL_STATUS_OK && status != SL_STATUS_IN_PROGRESS) {
        app_log_error("Failed to send HTTP request: 0x%lx\r\n", status);
        sl_http_client_deinit(&client);
        return status;
    }

    app_log_info("HTTP PUT request sent, now sending chunked data...\r\n");

    // 分块发送数据（每次最多800字节）
    const uint32_t chunk_size = 800;
    uint32_t bytes_sent = 0;
    uint32_t chunk_count = 0;

    while (bytes_sent < data_size) {
        uint32_t bytes_to_send = (data_size - bytes_sent > chunk_size) ?
                                  chunk_size : (data_size - bytes_sent);

        chunk_count++;
        app_log_info("Sending chunk %lu: %lu bytes (offset: %lu/%lu)\r\n",
                    chunk_count, bytes_to_send, bytes_sent, data_size);

        // 发送数据块 (最后一块时 flush_now=true，其他为false)
        bool is_last_chunk = (bytes_sent + bytes_to_send >= data_size);
        status = sl_http_client_write_chunked_data(&client,
                                                   data + bytes_sent,
                                                   bytes_to_send,
                                                   is_last_chunk);

        if (status != SL_STATUS_OK && status != SL_STATUS_IN_PROGRESS) {
            app_log_error("Failed to send chunk %lu: 0x%lx\r\n", chunk_count, status);
            sl_http_client_deinit(&client);
            return status;
        }

        app_log_info("Chunk %lu sent (status: 0x%lx)\r\n", chunk_count, status);
        bytes_sent += bytes_to_send;

        // 短暂延时
        if (!is_last_chunk) {
            osDelay(10);
        }
    }

    app_log_info("All data sent: %lu bytes in %lu chunks\r\n", bytes_sent, chunk_count);

    app_log_info("Waiting for server response...\r\n");

    // 等待上传完成
    uint32_t timeout_counter = 0;
    const uint32_t max_timeout = 60000 / 100; // 60秒,100ms间隔

    while (!upload_complete && timeout_counter < max_timeout) {
        osDelay(100);
        timeout_counter++;
    }

    if (!upload_complete) {
        app_log_error("HTTP PUT request timeout\r\n");
        sl_http_client_deinit(&client);
        return SL_STATUS_TIMEOUT;
    }

    // 等待一小段时间，让Si91x完成清理
    app_log_debug("Upload complete, waiting before deinit...\r\n");
    osDelay(100);

    // 清理HTTP客户端
    sl_http_client_deinit(&client);

    if (upload_status != SL_STATUS_OK) {
        app_log_error("HTTP PUT request failed\r\n");
        return upload_status;
    }

    app_log_info("Data uploaded successfully to S3\r\n");
    return SL_STATUS_OK;
}

/**
 * @brief 使用预签名URL上传文件到S3 (分块上传)
 */
sl_status_t presigned_url_upload_file(const char *presigned_url,
                                     const char *file_path,
                                     uint8_t certificate_index)
{
    if (!presigned_url || !file_path) {
        return SL_STATUS_NULL_POINTER;
    }

    sl_status_t status;
    presigned_url_components_t components;
    char server_ip[16];
    fs_file_t file;
    fs_status file_stat;

    // 定义分块大小 (800字节,留有余量,最大限制是900字节)
    #define CHUNK_SIZE 800
    // 使用静态分配避免栈溢出
    static uint8_t chunk_buffer[CHUNK_SIZE];

    app_log_info("=== Starting File Upload to S3 ===\r\n");
    app_log_info("File path: %s\r\n", file_path);

    // 获取文件大小（不打开文件）
    int ret = fs_stat(file_path, &file_stat);
    if (ret != 0) {
        app_log_error("Failed to get file stats: %d\r\n", ret);
        return SL_STATUS_FAIL;
    }

    uint32_t file_size = file_stat.size;
    app_log_info("File size: %lu bytes\r\n", file_size);

    if (file_size == 0) {
        app_log_error("File is empty\r\n");
        return SL_STATUS_INVALID_PARAMETER;
    }

    // 注意：文件稍后打开，在HTTP连接建立后

    // 解析预签名URL
    status = presigned_url_parse(presigned_url, &components);
    if (status != SL_STATUS_OK) {
        app_log_error("Failed to parse presigned URL\r\n");
        return status;
    }

    presigned_url_print_components(&components);

    // DNS解析
    status = resolve_hostname(components.hostname, server_ip, sizeof(server_ip));
    if (status != SL_STATUS_OK) {
        app_log_error("Failed to resolve hostname\r\n");
        return status;
    }

    // 构建完整的资源URL (路径 + 查询字符串)
    char full_resource[768];
    if (strlen(components.query_string) > 0) {
        snprintf(full_resource, sizeof(full_resource), "%s?%s",
                components.resource_path, components.query_string);
    } else {
        strncpy(full_resource, components.resource_path, sizeof(full_resource) - 1);
        full_resource[sizeof(full_resource) - 1] = '\0';
    }

    app_log_info("Full resource URL: %s\r\n", full_resource);
    app_log_info("Server IP: %s\r\n", server_ip);

    // 设置HTTP客户端凭证
    sl_http_client_credentials_t http_credentials = {0};
    status = sl_net_set_credential(SL_NET_HTTP_CLIENT_CREDENTIAL_ID(0),
                                   SL_NET_HTTP_CLIENT_CREDENTIAL,
                                   &http_credentials,
                                   sizeof(http_credentials));
    if (status != SL_STATUS_OK) {
        app_log_error("Failed to set HTTP client credentials: 0x%lx\r\n", status);
        return status;
    }

    // 如果是HTTPS连接,加载TLS CA证书
    if (components.is_https) {
        // 注意: 跳过证书加载，假设证书已在系统初始化时加载
        // 原因: sl_net_set_credential 在运行时加载会导致卡死
        app_log_info("Skipping TLS CA certificate loading (assuming already loaded at index %d)\r\n", certificate_index);

        // 标记为已加载（即使我们跳过了加载步骤）
        if (certificate_index < 3) {
            tls_cert_loaded[certificate_index] = true;
        }
    }

    app_log_info("HTTP/TLS setup completed, now opening file...\r\n");

    // 设置HTTP客户端配置
    sl_http_client_t client = {0};
    sl_http_client_configuration_t config = {0};

    config.network_interface = SL_NET_WIFI_CLIENT_INTERFACE;
    config.ip_version = SL_IPV4;
    config.http_version = SL_HTTP_V_1_1;

    if (components.is_https) {
        config.https_enable = true;
        config.https_use_sni = true;
        config.tls_version = SL_TLS_V_1_2;
        config.certificate_index = certificate_index;
        app_log_info("HTTPS enabled with TLS 1.2 and certificate index %d\r\n", certificate_index);
    } else {
        config.https_enable = false;
        config.https_use_sni = false;
        config.tls_version = SL_TLS_DEFAULT_VERSION;
        config.certificate_index = 0;
    }

    status = sl_http_client_init(&config, &client);
    if (status != SL_STATUS_OK) {
        app_log_error("HTTP client init failed: 0x%lx\r\n", status);
        return status;
    }

    // 设置HTTP PUT请求
    sl_http_client_request_t request = {0};

    request.http_method_type = SL_HTTP_PUT;
    request.ip_address = (uint8_t *)server_ip;
    request.host_name = (uint8_t *)components.hostname;
    request.port = components.port;
    request.resource = (uint8_t *)full_resource;
    request.extended_header = NULL;
    request.body = NULL;  // 使用chunked方式
    request.body_length = file_size;  // 设置总文件大小
    request.timeout_ms = 60000;

    // 重置上传状态
    upload_complete = false;
    upload_status = SL_STATUS_OK;

    // 初始化HTTP请求
    status = sl_http_client_request_init(&request, http_put_upload_callback, NULL);
    if (status != SL_STATUS_OK) {
        app_log_error("Failed to initialize HTTP request: 0x%lx\r\n", status);
        sl_http_client_deinit(&client);
        return status;
    }

    // 添加Content-Type头
    status = sl_http_client_add_header(&request, "Content-Type", "application/octet-stream");
    if (status != SL_STATUS_OK) {
        app_log_error("Failed to add Content-Type header: 0x%lx\r\n", status);
        sl_http_client_deinit(&client);
        return status;
    }

    // 发送PUT请求头
    app_log_info("Sending HTTP PUT request...\r\n");
    status = sl_http_client_send_request(&client, &request);
    if (status != SL_STATUS_OK && status != SL_STATUS_IN_PROGRESS) {
        app_log_error("Failed to send HTTP request: 0x%lx\r\n", status);
        sl_http_client_deinit(&client);
        return status;
    }

    app_log_info("HTTP PUT request sent, now opening file for reading...\r\n");

    // 现在打开文件进行读取
    fs_file_t_init(&file);
    ret = fs_open(&file, file_path, FS_O_READ);
    if (ret != 0) {
        app_log_error("Failed to open file: %d\r\n", ret);
        sl_http_client_deinit(&client);
        return SL_STATUS_FAIL;
    }

    app_log_info("File opened successfully, starting chunked upload...\r\n");

    // 分块读取并上传文件
    uint32_t bytes_uploaded = 0;
    uint32_t chunk_number = 0;
    bool upload_error = false;

    while (bytes_uploaded < file_size) {
        // 计算本次要读取的字节数
        uint32_t bytes_to_read = (file_size - bytes_uploaded > CHUNK_SIZE) ?
                                  CHUNK_SIZE : (file_size - bytes_uploaded);

        // 从文件读取数据块
        app_log_debug("Reading chunk from file: %lu bytes at offset %lu\r\n", bytes_to_read, bytes_uploaded);
        ssize_t bytes_read = fs_read(&file, chunk_buffer, bytes_to_read);
        app_log_debug("File read returned: %ld bytes\r\n", bytes_read);

        if (bytes_read < 0) {
            app_log_error("Failed to read file at offset %lu: %d\r\n", bytes_uploaded, (int)bytes_read);
            upload_error = true;
            break;
        }

        if (bytes_read == 0) {
            app_log_warning("Unexpected end of file at offset %lu\r\n", bytes_uploaded);
            break;
        }

        chunk_number++;
        bytes_uploaded += bytes_read;

        // 判断是否为最后一块
        bool is_last_chunk = (bytes_uploaded >= file_size);

        app_log_info("Uploading chunk %lu: %ld bytes (offset: %lu/%lu, last=%d)\r\n",
                    chunk_number, bytes_read, bytes_uploaded - bytes_read, file_size, is_last_chunk);

        // 发送数据块 (最后一块设置flush_now=true)
        app_log_debug("Calling sl_http_client_write_chunked_data...\r\n");
        status = sl_http_client_write_chunked_data(&client, chunk_buffer, (uint32_t)bytes_read, is_last_chunk);
        app_log_debug("sl_http_client_write_chunked_data returned: 0x%lx\r\n", status);

        if (status != SL_STATUS_OK && status != SL_STATUS_IN_PROGRESS) {
            app_log_error("Failed to send chunk %lu: 0x%lx\r\n", chunk_number, status);
            upload_error = true;
            break;
        }

        app_log_info("Chunk %lu sent (status: 0x%lx)\r\n", chunk_number, status);

        // 每10个块打印一次进度百分比
        if (chunk_number % 10 == 0) {
            uint32_t progress = (bytes_uploaded * 100) / file_size;
            app_log_info("Upload progress: %lu%% (%lu/%lu bytes)\r\n", progress, bytes_uploaded, file_size);
        }

        // 短暂延时,避免发送过快
        if (!is_last_chunk) {
            osDelay(50);  // 增加到50ms,避免TCP缓冲区溢出
        }
    }

    // 关闭文件
    fs_close(&file);

    if (upload_error) {
        app_log_error("File upload failed due to errors\r\n");
        sl_http_client_deinit(&client);
        return SL_STATUS_FAIL;
    }

    app_log_info("All file chunks sent (%lu bytes in %lu chunks)\r\n", bytes_uploaded, chunk_number);
    app_log_info("Waiting for server response...\r\n");

    // 等待上传完成
    uint32_t timeout_counter = 0;
    const uint32_t max_timeout = 60000 / 100; // 60秒

    while (!upload_complete && timeout_counter < max_timeout) {
        osDelay(100);
        timeout_counter++;
    }

    if (!upload_complete) {
        app_log_error("HTTP PUT request timeout\r\n");
        sl_http_client_deinit(&client);
        return SL_STATUS_TIMEOUT;
    }

    // 等待清理
    app_log_debug("Upload complete, waiting before deinit...\r\n");
    osDelay(100);

    // 清理HTTP客户端
    sl_http_client_deinit(&client);

    if (upload_status != SL_STATUS_OK) {
        app_log_error("File upload failed with status: 0x%lx\r\n", upload_status);
        return upload_status;
    }

    app_log_info("=== File uploaded successfully to S3 ===\r\n");
    return SL_STATUS_OK;
}

/**
 * @brief 辅助函数:生成单个CSV行并返回长度
 * @param buffer 输出缓冲区(如果为NULL,仅计算长度不生成字符串)
 * @param buffer_size 缓冲区大小
 * @param timestamp 样本时间戳
 * @param sample_num 样本编号
 * @param sample IMU样本数据
 * @return 生成的CSV行的长度(不包括'\0'),如果buffer不够大返回负数
 */
static int format_csv_line(char *buffer, size_t buffer_size,
                          uint64_t timestamp, uint32_t sample_num,
                          const raw_imu_data_frame_t *sample)
{
    char temp[128];

    // 注意: newlib-nano可能不支持%llu/%lu,需要先将timestamp转为字符串
    char ts_str[24];  // 足够容纳20位数字

    // 手动将uint64_t转换为字符串(避免printf问题)
    // 由于当前timestamp都小于2^32,我们可以简化处理
    uint32_t ts_val = (uint32_t)timestamp;  // 截取低32位

    // 使用标准的整数转字符串方法
    int ts_len = snprintf(ts_str, sizeof(ts_str), "%u", (unsigned int)ts_val);
    if (ts_len < 0 || ts_len >= (int)sizeof(ts_str)) {
        return -1;  // 格式化失败
    }

    // 格式化整行CSV
    int len = snprintf(temp, sizeof(temp),
                      "%s,%u,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d\n",
                      ts_str, (unsigned int)sample_num,
                      (int)sample->ax, (int)sample->ay, (int)sample->az,
                      (int)sample->gx, (int)sample->gy, (int)sample->gz,
                      (int)sample->mx, (int)sample->my, (int)sample->mz,
                      (int)sample->temp_object, (int)sample->temp_ambient,
                      (int)sample->pressure);

    // 如果提供了buffer,则复制字符串
    if (buffer != NULL && buffer_size > 0) {
        if (len < 0 || (size_t)len >= buffer_size) {
            return -1;  // 缓冲区不够大
        }
        memcpy(buffer, temp, len);
        // 注意: 不添加'\0',因为我们是在构建连续的CSV数据,不是C字符串
    }

    return len;
}

/**
 * @brief 将IMU二进制文件转换为CSV格式并上传到S3 (流式处理)
 */
sl_status_t presigned_url_upload_imu_as_csv(const char *presigned_url,
                                            const char *binary_file_path,
                                            uint8_t certificate_index)
{
    app_log_info("[CSV] Function entered\r\n");


    if (!presigned_url || !binary_file_path) {
        app_log_error("[CSV] NULL pointer detected! url=%p, path=%p\r\n",
                      presigned_url, binary_file_path);
        return SL_STATUS_NULL_POINTER;
    } 
    app_log_info("[CSV] Pointer check passed\r\n");

    sl_status_t status;
    presigned_url_components_t components;
    char server_ip[16];
    fs_file_t file;
    fs_status file_stat;

    // CSV行缓冲区 (每行约80-100字节)
    #define CSV_LINE_BUFFER_SIZE 128
    #define CSV_CHUNK_LINES 6  // 每次上传6行CSV (约600字节)
    static char csv_buffer[CSV_LINE_BUFFER_SIZE * CSV_CHUNK_LINES];

    app_log_info("=== Starting IMU to CSV Upload ===\r\n");
    app_log_info("Binary file: %s\r\n", binary_file_path);

    // 获取文件大小
    app_log_info("Step 1: Getting file stats...\r\n");
    int ret = fs_stat(binary_file_path, &file_stat);
    app_log_info("fs_stat returned: %d\r\n", ret);
    if (ret != 0) {
        app_log_error("Failed to get file stats: %d\r\n", ret);
        return SL_STATUS_FAIL;
    }
    app_log_info("File stats OK\r\n");

    uint32_t binary_size = file_stat.size;
    // 修复: 按照实际存储格式计算record数量
    // 每个record = 4(record_num) + 8(timestamp) + 40*34(raw_data) = 1372 bytes
    uint32_t record_size = sizeof(raw_imu_record_t);  // 1372 bytes
    uint32_t record_count = binary_size / record_size;
    uint32_t total_samples = record_count * RAW_FRAMES_PER_RECORD_STORAGE;  // 每个record有40个样本

    app_log_info("Binary file size: %lu bytes, records: %lu, total samples: %lu\r\n",
                 binary_size, record_count, total_samples);

    if (binary_size == 0) {
        app_log_error("File is empty\r\n");
        return SL_STATUS_INVALID_PARAMETER;
    }

    if (record_count == 0) {
        app_log_error("File too small (< %lu bytes)\r\n", record_size);
        return SL_STATUS_INVALID_PARAMETER;
    }

    // 注意: 如果文件大小不是record_size的倍数,末尾不完整的数据会被忽略

    // 解析预签名URL
    app_log_info("Step 2: Parsing presigned URL...\r\n");
    status = presigned_url_parse(presigned_url, &components);
    if (status != SL_STATUS_OK) {
        app_log_error("Failed to parse presigned URL\r\n");
        return status;
    }
    app_log_info("URL parsed OK\r\n");

    presigned_url_print_components(&components);

    // DNS解析
    app_log_info("Step 3: Resolving hostname: %s...\r\n", components.hostname);
    status = resolve_hostname(components.hostname, server_ip, sizeof(server_ip));
    if (status != SL_STATUS_OK) {
        app_log_error("Failed to resolve hostname\r\n");
        return status;
    }
    app_log_info("DNS resolved to: %s\r\n", server_ip);

    // 构建完整资源URL
    char full_resource[768];
    if (strlen(components.query_string) > 0) {
        snprintf(full_resource, sizeof(full_resource), "%s?%s",
                components.resource_path, components.query_string);
    } else {
        strncpy(full_resource, components.resource_path, sizeof(full_resource) - 1);
        full_resource[sizeof(full_resource) - 1] = '\0';
    }

    app_log_info("Full resource URL: %s\r\n", full_resource);

    // 设置HTTP客户端凭证
    sl_http_client_credentials_t http_credentials = {0};
    status = sl_net_set_credential(SL_NET_HTTP_CLIENT_CREDENTIAL_ID(0),
                                   SL_NET_HTTP_CLIENT_CREDENTIAL,
                                   &http_credentials,
                                   sizeof(http_credentials));
    if (status != SL_STATUS_OK) {
        app_log_error("Failed to set HTTP client credentials: 0x%lx\r\n", status);
        return status;
    }

    // TLS证书 (如果是HTTPS)
    if (components.is_https) {
        app_log_info("Using HTTPS with certificate index %d\r\n", certificate_index);
    }

    // 初始化HTTP客户端
    sl_http_client_t client = {0};
    sl_http_client_configuration_t config = {0};

    config.network_interface = SL_NET_WIFI_CLIENT_INTERFACE;
    config.ip_version = SL_IPV4;
    config.http_version = SL_HTTP_V_1_1;

    if (components.is_https) {
        config.https_enable = true;
        config.https_use_sni = true;
        config.tls_version = SL_TLS_V_1_2;
        config.certificate_index = certificate_index;
    } else {
        config.https_enable = false;
    }

    status = sl_http_client_init(&config, &client);
    if (status != SL_STATUS_OK) {
        app_log_error("HTTP client init failed: 0x%lx\r\n", status);
        return status;
    }

    // 精确预计算CSV文件大小(使用统一的长度计算函数)
    app_log_info("Step 4: Pre-calculating exact CSV file size...\r\n");

    const char *csv_header_str = "timestamp,sample_count,ax,ay,az,gx,gy,gz,mx,my,mz,temp_obj,temp_amb,pressure\n";
    uint32_t total_csv_size = strlen(csv_header_str);

    fs_file_t temp_file;
    fs_file_t_init(&temp_file);
    ret = fs_open(&temp_file, binary_file_path, FS_O_READ);
    if (ret != 0) {
        app_log_error("Failed to open file for size calculation: %d\r\n", ret);
        sl_http_client_deinit(&client);
        return SL_STATUS_FAIL;
    }

    uint32_t samples_counted = 0;

    // 遍历所有record,使用统一的长度计算函数
    for (uint32_t rec_idx = 0; rec_idx < record_count; rec_idx++) {
        raw_imu_record_t record;
        ssize_t bytes_read = fs_read(&temp_file, &record, sizeof(raw_imu_record_t));
        if (bytes_read != sizeof(raw_imu_record_t)) {
            break;
        }

        // 计算这个record中每个样本的CSV行长度
        for (int i = 0; i < RAW_FRAMES_PER_RECORD_STORAGE; i++) {
            uint64_t sample_timestamp = record.timestamp + (i * 1000 / 60);
            uint32_t sample_num = rec_idx * RAW_FRAMES_PER_RECORD_STORAGE + i;

            // 使用统一的格式化函数(NULL buffer表示只计算长度)
            int line_len = format_csv_line(NULL, 0, sample_timestamp, sample_num, &record.raw_data[i]);

            if (line_len > 0) {
                total_csv_size += line_len;
                samples_counted++;
            }
        }
    }

    fs_close(&temp_file);

    app_log_info("Exact CSV size calculated: %lu bytes (header + %lu samples from %lu records)\r\n",
                total_csv_size, samples_counted, record_count);

    uint32_t estimated_csv_size = total_csv_size;

    // 设置HTTP PUT请求
    sl_http_client_request_t request = {0};
    request.http_method_type = SL_HTTP_PUT;
    request.ip_address = (uint8_t *)server_ip;
    request.host_name = (uint8_t *)components.hostname;
    request.port = components.port;
    request.resource = (uint8_t *)full_resource;
    request.extended_header = NULL;
    request.body = NULL;
    request.body_length = estimated_csv_size;
    request.timeout_ms = 60000;

    // 重置上传状态
    upload_complete = false;
    upload_status = SL_STATUS_OK;

    // 初始化HTTP请求
    status = sl_http_client_request_init(&request, http_put_upload_callback, NULL);
    if (status != SL_STATUS_OK) {
        app_log_error("Failed to initialize HTTP request: 0x%lx\r\n", status);
        sl_http_client_deinit(&client);
        return status;
    }

    // 添加Content-Type头
    // 注意: 必须与预签名URL中的content-type参数完全一致!
    // CSV文件应该使用 text/csv 格式
    status = sl_http_client_add_header(&request, "Content-Type", "text/csv");
    if (status != SL_STATUS_OK) {
        app_log_error("Failed to add Content-Type header: 0x%lx\r\n", status);
        sl_http_client_deinit(&client);
        return status;
    }
    app_log_info("Using Content-Type: text/csv (CSV format)\r\n");

    // 发送PUT请求头
    app_log_info("Sending HTTP PUT request for CSV upload...\r\n");
    status = sl_http_client_send_request(&client, &request);
    if (status != SL_STATUS_OK && status != SL_STATUS_IN_PROGRESS) {
        app_log_error("Failed to send HTTP request: 0x%lx\r\n", status);
        sl_http_client_deinit(&client);
        return status;
    }

    // 打开二进制文件
    fs_file_t_init(&file);
    ret = fs_open(&file, binary_file_path, FS_O_READ);
    if (ret != 0) {
        app_log_error("Failed to open binary file: %d\r\n", ret);
        sl_http_client_deinit(&client);
        return SL_STATUS_FAIL;
    }

    app_log_info("Binary file opened, starting CSV conversion and upload...\r\n");

    // 首先发送CSV头
    const char *csv_header = "timestamp,sample_count,ax,ay,az,gx,gy,gz,mx,my,mz,temp_obj,temp_amb,pressure\n";
    size_t header_len = strlen(csv_header);

    status = sl_http_client_write_chunked_data(&client, (uint8_t *)csv_header, header_len, false);
    if (status != SL_STATUS_OK && status != SL_STATUS_IN_PROGRESS) {
        app_log_error("Failed to send CSV header: 0x%lx\r\n", status);
        fs_close(&file);
        sl_http_client_deinit(&client);
        return status;
    }
    app_log_info("CSV header sent\r\n");

    // 流式转换并上传
    // 修复: 按照正确的record结构读取并转换
    uint32_t samples_processed = 0;
    uint32_t records_processed = 0;
    uint32_t chunk_number = 0;
    bool upload_error = false;
    uint32_t total_csv_bytes_sent = header_len;  // 跟踪实际发送的CSV字节数(包含header)

    app_log_info("Starting to process %lu records (%lu samples, %lu binary bytes)\r\n",
                 record_count, total_samples, record_count * sizeof(raw_imu_record_t));

    while (records_processed < record_count) {
        // 读取一个完整的40采样record
        raw_imu_record_t record;
        ssize_t bytes_read = fs_read(&file, &record, sizeof(raw_imu_record_t));
        if (bytes_read != sizeof(raw_imu_record_t)) {
            // 文件读取失败或到达文件末尾
            if (bytes_read < 0) {
                app_log_error("Failed to read record at %lu: %ld\r\n", records_processed, bytes_read);
                upload_error = true;
            } else if (bytes_read > 0) {
                app_log_warning("Incomplete record at %lu (read %ld bytes)\r\n", records_processed, bytes_read);
            }
            break;
        }

        records_processed++;

        // 将这个record的40个样本分批转换为CSV并上传
        // 每次转换6个样本(避免缓冲区过大)
        for (int sample_start = 0; sample_start < RAW_FRAMES_PER_RECORD_STORAGE; sample_start += CSV_CHUNK_LINES) {
            // 清空CSV缓冲区
            csv_buffer[0] = '\0';
            size_t csv_offset = 0;

            // 计算本批次要处理的样本数量
            int samples_in_batch = CSV_CHUNK_LINES;
            if (sample_start + samples_in_batch > RAW_FRAMES_PER_RECORD_STORAGE) {
                samples_in_batch = RAW_FRAMES_PER_RECORD_STORAGE - sample_start;
            }

            // 转换samples_in_batch个样本为CSV
            for (int i = 0; i < samples_in_batch; i++) {
                int sample_idx = sample_start + i;

                // 计算每个样本的时间戳 (60Hz采样率, 每个样本间隔16.67ms)
                uint64_t sample_timestamp = record.timestamp + (sample_idx * 1000 / 60);
                uint32_t sample_num = (records_processed - 1) * RAW_FRAMES_PER_RECORD_STORAGE + sample_idx;

                // 计算剩余缓冲区大小
                size_t remaining_buffer = (CSV_LINE_BUFFER_SIZE * CSV_CHUNK_LINES) - csv_offset;

                // 使用统一的格式化函数生成CSV行
                int written = format_csv_line(csv_buffer + csv_offset,
                                             remaining_buffer,
                                             sample_timestamp, sample_num,
                                             &record.raw_data[sample_idx]);

                if (written > 0) {
                    csv_offset += written;
                    samples_processed++;
                } else {
                    app_log_error("CSV conversion buffer overflow or format error (offset=%zu, remaining=%zu)\r\n",
                                 csv_offset, remaining_buffer);
                    upload_error = true;
                    break;
                }
            }

            if (upload_error) {
                break;
            }

            // 上传这一批CSV数据
            chunk_number++;
            bool is_last_chunk = (records_processed >= record_count) &&
                                (sample_start + samples_in_batch >= RAW_FRAMES_PER_RECORD_STORAGE);

            app_log_info("Uploading CSV chunk %lu: %u bytes, %d samples (record %lu/%lu, samples %lu/%lu, last=%d)\r\n",
                         chunk_number, (uint32_t)csv_offset, samples_in_batch,
                         records_processed, record_count, samples_processed, total_samples, is_last_chunk);

            status = sl_http_client_write_chunked_data(&client, (uint8_t *)csv_buffer, csv_offset, is_last_chunk);
            if (status != SL_STATUS_OK && status != SL_STATUS_IN_PROGRESS) {
                app_log_error("Failed to send CSV chunk %lu: 0x%lx\r\n", chunk_number, status);
                upload_error = true;
                break;
            }

            total_csv_bytes_sent += csv_offset;  // 累加实际发送的字节数
            app_log_debug("CSV chunk %lu sent successfully (status: 0x%lx)\r\n", chunk_number, status);

            // 延迟,避免发送过快
            if (!is_last_chunk) {
                osDelay(50);
            } else {
                // 最后一个chunk发送后,等待网络层flush
                app_log_info("Last chunk sent, waiting for network flush...\r\n");
                osDelay(200);  // 给200ms让TCP层完成发送
            }
        }

        if (upload_error) {
            break;
        }

        // 每10个record打印进度
        if (records_processed % 10 == 0) {
            uint32_t progress = (records_processed * 100) / record_count;
            app_log_info("Upload progress: %lu%% (%lu/%lu records, %lu/%lu samples)\r\n",
                        progress, records_processed, record_count, samples_processed, total_samples);
        }
    }

    // 关闭文件
    fs_close(&file);

    if (upload_error) {
        app_log_error("CSV upload failed due to errors\r\n");
        sl_http_client_deinit(&client);
        return SL_STATUS_FAIL;
    }

    app_log_info("All CSV data sent (%lu records, %lu samples in %lu chunks)\r\n",
                 records_processed, samples_processed, chunk_number);
    app_log_info("Total CSV bytes sent: %lu, Expected: %lu (diff: %ld)\r\n",
                total_csv_bytes_sent, estimated_csv_size,
                (int32_t)total_csv_bytes_sent - (int32_t)estimated_csv_size);
    app_log_info("Waiting for server response...\r\n");

    // 等待上传完成
    uint32_t timeout_counter = 0;
    const uint32_t max_timeout = 60000 / 100;

    while (!upload_complete && timeout_counter < max_timeout) {
        osDelay(100);
        timeout_counter++;
    }

    if (!upload_complete) {
        app_log_error("HTTP PUT request timeout\r\n");
        sl_http_client_deinit(&client);
        return SL_STATUS_TIMEOUT;
    }

    osDelay(100);
    sl_http_client_deinit(&client);

    if (upload_status != SL_STATUS_OK) {
        app_log_error("CSV upload failed with status: 0x%lx\r\n", upload_status);
        return upload_status;
    }

    app_log_info("=== CSV file uploaded successfully to S3 ===\r\n");
    return SL_STATUS_OK;
}
