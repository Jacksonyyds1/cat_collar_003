/**
 * @file simplified_version_downloader.c
 * @brief 基于现有wifi_ota_manager代码的简化版本下载器实现
 * @author YQ23310
 * @date 2025-09-16
 */

#include "simplified_version_downloader.h"
#include "wifi_ota_config.h"
#include "app_log.h"
#include "sl_wifi.h"
#include "sl_net.h"
#include "sl_net_dns.h"
#include "sl_http_client.h"
#include "version_manager.h"
#include "cmsis_os2.h"
#include <string.h>
#include <stdlib.h>
#include <stdio.h>

// Configuration for version download
#define VERSION_HOSTNAME "cat-firmware-bucket-001.s3.us-east-2.amazonaws.com"
#define VERSION_RESOURCE "/firmware/version.txt"
#define VERSION_PORT 80  // HTTP (avoid HTTPS certificate issues)
#define MAX_DNS_RETRY_COUNT 5
#define DNS_TIMEOUT 10000
#define HTTP_TIMEOUT 30000
#define VERSION_BUFFER_SIZE 256

// Static variables for HTTP response handling
static char downloaded_version[64] = {0};
static bool version_download_complete = false;
static bool version_download_success = false;

// DNS resolution function (based on wifi_http_event.c)
static sl_status_t resolve_version_server_ip(const char *hostname, uint8_t *server_ip)
{
    sl_status_t status;
    sl_ip_address_t dns_query_rsp = {0};
    uint32_t server_address;
    int32_t dns_retry_count = MAX_DNS_RETRY_COUNT;

    app_log_info("Resolving hostname: %s\r\n", hostname);

    do {
        status = sl_net_dns_resolve_hostname((const char *)hostname,
                                           DNS_TIMEOUT,
                                           SL_NET_DNS_TYPE_IPV4,
                                           &dns_query_rsp);
        dns_retry_count--;
    } while ((dns_retry_count != 0) && (status != SL_STATUS_OK));

    if (status != SL_STATUS_OK) {
        app_log_error("DNS resolution failed for %s: 0x%lx\r\n", hostname, status);
        return status;
    }

    server_address = dns_query_rsp.ip.v4.value;
    sprintf((char *)server_ip,
            "%ld.%ld.%ld.%ld",
            server_address & 0x000000ff,
            (server_address & 0x0000ff00) >> 8,
            (server_address & 0x00ff0000) >> 16,
            (server_address & 0xff000000) >> 24);

    app_log_info("Resolved IP address: %s\r\n", (char *)server_ip);
    return SL_STATUS_OK;
}

// HTTP GET response callback (based on wifi_http_event.c)
static sl_status_t version_get_response_callback(const sl_http_client_t *client,
                                               sl_http_client_event_t event,
                                               void *data,
                                               void *request_context)
{
    UNUSED_PARAMETER(client);
    UNUSED_PARAMETER(event);
    UNUSED_PARAMETER(request_context);

    sl_http_client_response_t *get_response = (sl_http_client_response_t *)data;

    app_log_debug("HTTP GET Response - Status: 0x%X, Code: %u, Data Length: %u\r\n",
                  get_response->status, get_response->http_response_code, get_response->data_length);

    if (get_response->status != SL_STATUS_OK) {
        app_log_error("HTTP GET failed with status: 0x%X\r\n", get_response->status);
        version_download_success = false;
        version_download_complete = true;
        return SL_STATUS_FAIL;
    }

    if (get_response->http_response_code != 200) {
        app_log_error("HTTP response code: %u\r\n", get_response->http_response_code);
        version_download_success = false;
        version_download_complete = true;
        return SL_STATUS_FAIL;
    }

    // Copy response data
    if (get_response->data_buffer && get_response->data_length > 0) {
        size_t copy_len = (get_response->data_length < sizeof(downloaded_version) - 1) ?
                         get_response->data_length : sizeof(downloaded_version) - 1;
        memcpy(downloaded_version, get_response->data_buffer, copy_len);
        downloaded_version[copy_len] = '\0';

        app_log_info("Downloaded version data: '%s'\r\n", downloaded_version);
    }

    if (get_response->end_of_data) {
        version_download_success = true;
        version_download_complete = true;
        app_log_info("Version download completed successfully\r\n");
    }

    return SL_STATUS_OK;
}

// Network diagnostics function
static sl_status_t diagnose_network_status(void)
{
    app_log_info("=== Network Diagnostics ===\r\n");

    // Check WiFi connection status (simplified check)
    sl_wifi_interface_t interface = SL_WIFI_CLIENT_2_4GHZ_INTERFACE;
    app_log_info("Checking WiFi interface: %d\r\n", interface);

    // Try to resolve a known good hostname first
    sl_ip_address_t dns_test = {0};
    sl_status_t status = sl_net_dns_resolve_hostname("8.8.8.8", 5000, SL_NET_DNS_TYPE_IPV4, &dns_test);
    if (status == SL_STATUS_OK) {
        app_log_info("DNS test (8.8.8.8) successful\r\n");
    } else {
        app_log_error("DNS test (8.8.8.8) failed: 0x%lx\r\n", status);
    }

    // Try Google DNS
    status = sl_net_dns_resolve_hostname("google.com", 5000, SL_NET_DNS_TYPE_IPV4, &dns_test);
    if (status == SL_STATUS_OK) {
        app_log_info("DNS test (google.com) successful\r\n");
    } else {
        app_log_error("DNS test (google.com) failed: 0x%lx\r\n", status);
    }

    app_log_info("=== End Network Diagnostics ===\r\n");
    return SL_STATUS_OK;
}

sl_status_t simplified_download_version(char *version_buffer, size_t buffer_size)
{
    if (!version_buffer || buffer_size == 0) {
        return SL_STATUS_INVALID_PARAMETER;
    }

    app_log_info("Starting simplified version download...\r\n");

    // Reset static variables
    memset(downloaded_version, 0, sizeof(downloaded_version));
    version_download_complete = false;
    version_download_success = false;

    // Use real HTTP download to get version from cloud
    app_log_info("Starting real HTTP download from cloud...\r\n");

    sl_status_t status;
    uint8_t server_ip[16];

    // Resolve DNS
    status = resolve_version_server_ip(VERSION_HOSTNAME, server_ip);
    if (status != SL_STATUS_OK) {
        app_log_error("Failed to resolve server IP\r\n");
        return status;
    }

    // Step 2: Setup HTTP client credentials (required before client init)
    sl_http_client_credentials_t empty_cred = {0};
    status = sl_net_set_credential(SL_NET_HTTP_CLIENT_CREDENTIAL_ID(0),
                                   SL_NET_HTTP_CLIENT_CREDENTIAL,
                                   &empty_cred,
                                   sizeof(empty_cred));
    if (status != SL_STATUS_OK) {
        app_log_error("Failed to set HTTP client credentials: 0x%lx\r\n", status);
        return status;
    }

    // Step 3: Set up HTTP client configuration
    sl_http_client_t client = {0};
    sl_http_client_configuration_t config = {0};

    config.network_interface = SL_NET_WIFI_CLIENT_INTERFACE;
    config.ip_version = SL_IPV4;
    config.http_version = SL_HTTP_V_1_1;

    status = sl_http_client_init(&config, &client);
    if (status != SL_STATUS_OK) {
        app_log_error("HTTP client init failed: 0x%lx\r\n", status);
        return status;
    }

    // Set up HTTP request
    sl_http_client_request_t request = {0};

    request.http_method_type = SL_HTTP_GET;
    request.ip_address = (uint8_t *)server_ip;
    request.host_name = (uint8_t *)VERSION_HOSTNAME;
    request.port = VERSION_PORT;
    request.resource = (uint8_t *)VERSION_RESOURCE;
    request.extended_header = NULL;
    request.body = NULL;
    request.body_length = 0;
    request.timeout_ms = HTTP_TIMEOUT;

    // Initialize HTTP request
    status = sl_http_client_request_init(&request, version_get_response_callback, NULL);
    if (status != SL_STATUS_OK) {
        app_log_error("Failed to initialize HTTP request: 0x%lx\r\n", status);
        sl_http_client_deinit(&client);
        return status;
    }

    // Send request
    app_log_info("Sending HTTP GET request to %s%s\r\n", VERSION_HOSTNAME, VERSION_RESOURCE);
    status = sl_http_client_send_request(&client, &request);
    if (status != SL_STATUS_OK && status != SL_STATUS_IN_PROGRESS) {
        app_log_error("Failed to send HTTP request: 0x%lx\r\n", status);
        sl_http_client_deinit(&client);
        return status;
    }

    // SL_STATUS_IN_PROGRESS (0x5) is expected for async operations
    if (status == SL_STATUS_IN_PROGRESS) {
        app_log_info("HTTP request sent, waiting for async response...\r\n");
    }

    // Wait for response
    uint32_t timeout_counter = 0;
    const uint32_t max_timeout = HTTP_TIMEOUT / 100; // 100ms intervals

    while (!version_download_complete && timeout_counter < max_timeout) {
        osDelay(100);
        timeout_counter++;
    }

    sl_http_client_deinit(&client);

    if (!version_download_complete) {
        app_log_error("HTTP request timeout\r\n");
        return SL_STATUS_TIMEOUT;
    }

    if (!version_download_success) {
        app_log_error("HTTP request failed\r\n");
        return SL_STATUS_FAIL;
    }

    // If we reach here, the download was successful
    app_log_info("Version download completed successfully\r\n");

    // Copy result
    size_t copy_len = strlen(downloaded_version);
    if (copy_len >= buffer_size) {
        copy_len = buffer_size - 1;
    }

    memcpy(version_buffer, downloaded_version, copy_len);
    version_buffer[copy_len] = '\0';

    app_log_info("Version download successful: %s\r\n", version_buffer);
    return SL_STATUS_OK;
}

bool simplified_validate_version(const char *version_str)
{
    if (!version_str) {
        return false;
    }

    // Check for 3-part version format: major.minor.patch
    int major, minor, patch;
    int parsed = sscanf(version_str, "%d.%d.%d", &major, &minor, &patch);

    if (parsed != 3) {
        app_log_warning("Version validation failed: expected 3 parts, got %d\r\n", parsed);
        return false;
    }

    // Validate ranges
    if (major < 0 || major > 255 ||
        minor < 0 || minor > 255 ||
        patch < 0 || patch > 255) {
        app_log_warning("Version validation failed: values out of range\r\n");
        return false;
    }

    return true;
}

sl_status_t simplified_test_version_download(void)
{
    app_log_info("=== Version Download Test ===\r\n");

    // Run network diagnostics first
    diagnose_network_status();

    // Test version download
    char test_version[64];
    sl_status_t status = simplified_download_version(test_version, sizeof(test_version));

    if (status == SL_STATUS_OK) {
        app_log_info("Version download test PASSED: %s\r\n", test_version);

        // Test validation
        if (simplified_validate_version(test_version)) {
            app_log_info("Version validation test PASSED\r\n");
        } else {
            app_log_error("Version validation test FAILED\r\n");
            status = SL_STATUS_FAIL;
        }
    } else {
        app_log_error("Version download test FAILED: 0x%lx\r\n", status);
    }

    app_log_info("=== End Version Download Test ===\r\n");
    return status;
}

sl_status_t get_remote_version_for_ota(char *version_buffer, size_t buffer_size)
{
    // Direct wrapper for OTA integration
    return simplified_download_version(version_buffer, buffer_size);
}