#include "FreeRTOS.h"
#include "ble_data_parse.h"
#include "cmsis_os2.h"
#include "time.h"
// #include "sys.h"
// #include "task.h"
// #include "queue.h"
#include "app_log.h"
#include "common.h"
#include "ble_app_cat.h"
#include "chekr_dash.h"
#include "chekr_record.h"
#include "rsi_bt_common_apis.h"
#include "sl_constants.h"
#include "wifi_app.h"
#include "storage_api.h"
#include "blinky.h"
#include "lsm6dsv.h"
#include "bmm350.h"
#include "mlx90632.h"
#include "spa06_003.h"
#include "sl_wifi.h"
#include "presigned_url_handler.h"

typedef int (*command_funcp_t)(char *data, int len);

typedef struct {
	commands_list_t command;
	command_funcp_t func;
	uint8_t frame_len;
} cmd_jump_entry_t;


// command declarations
static int get_device_mac_addr(char *data, int len);
static int get_device_system_info(char *data, int len);

// TODO: remove unused attribute after included in jump table
static int get_user_info(char *data, int len) __attribute__((unused));
static int set_dog_collar_position(char *data, int len);
static int set_dog_size(char *data, int len);
static int get_epoch_rtc(char *data, int len);
static int set_epoch_rtc(char *data, int len);
static int start_stop_raw_data_harvesting(char *data, int len) __attribute__((unused));
static int start_stop_activity_data_harvesting(char *data, int len) __attribute__((unused));
static int start_stop_periodic_dashboard_status_info(char *data, int len);
static int ble_status_show(char *data, int len);
static int ble_connected_show(char *data, int len);
static int factory_reset(char *data, int len) __attribute__((unused));
static int reboot(char *data, int len);
static int system_alarm_status_notif(char *data, int len) __attribute__((unused));
static int system_general_notif(char *data, int len) __attribute__((unused));
static int read_raw_rec_session_data(char *data, int len) __attribute__((unused));
static int read_activity_rec_session_data(char *data, int len) __attribute__((unused));
static int read_device_log_info(char *data, int len) __attribute__((unused));
static int store_wifi_credentials(char *data, int len) __attribute__((unused));
static int get_wifi_credentials(char *data, int len) __attribute__((unused));
static int get_wifi_status(char *data, int len) __attribute__((unused));
static int get_wifi_mac_addr(char *data, int len);
static int read_dashboard_info(char *data, int len);
static int read_all_sensors_data(char *data, int len);
static int test_upload_to_s3(char *data, int len);

// command jump table
static cmd_jump_entry_t command_jump_table[] = {

	// these commands are called after connection
	{SET_EPOCH_RTC, set_epoch_rtc, SET_EPOCH_RTC_FRAME_LEN},
	{GET_EPOCH_RTC, get_epoch_rtc, GET_EPOCH_RTC_FRAME_LEN},
	{SET_DOG_COLLAR_POSITION, set_dog_collar_position, SET_DOG_COLLAR_POS_FRAME_LEN},
	{SET_DOG_SIZE, set_dog_size, SET_DOG_SIZE_FRAME_LEN},
	{READ_DASHBOARD_INFO, read_dashboard_info, READ_DASHBOARD_INFO_FRAME_LEN},

	// these commands are used for a typical raw data recording session
	{START_STOP_RECORDING_SESSION, start_stop_rec_session, START_STOP_REC_SESSION_FRAME_LEN},
	//0x11
	{READ_REC_SESSION_DETAILS_RAW_IMU, read_rec_session_details_raw_imu, READ_REC_SESSION_DETAILS_FRAME_LEN},
	{READ_REC_SESSION_DATA_RAW_IMU, read_rec_session_data_raw_imu, READ_REC_SESSION_DATA_FRAME_LEN},
	{READ_REC_SESSION_DETAILS_ACTIVITY, read_rec_session_details_activity, READ_REC_SESSION_DETAILS_FRAME_LEN},
	{READ_REC_SESSION_DATA_ACTIVITY, read_rec_session_data_activity, READ_REC_SESSION_DATA_FRAME_LEN},

	// unsure if and when these are used
	{GET_DEVICE_MAC_ADDR, get_device_mac_addr, GET_DEVICE_MAC_ADDR_FRAME_LEN},
	{GET_DEVICE_SYSTEM_INFO, get_device_system_info, GET_DEVICE_SYSTEM_INFO_FRAME_LEN},
	{CAT_FACTORY_RESET, factory_reset, FACTORY_RESET_FRAME_LEN},
	{REBOOT, reboot, REBOOT_FRAME_LEN},
	{BLE_STATUS_SHOW, ble_status_show, BLE_STATUS_SHOW_FRAME_LEN},
	{BLE_CONNECTED_SHOW, ble_connected_show, BLE_CONNECTED_SHOW_FRAME_LEN},
	{START_STOP_PERIODIC_DASHBOARD_STATUS_INFO, start_stop_periodic_dashboard_status_info, START_STOP_PERIODIC_DASH_FRAME_LEN},

	// fill in more commands as necessary here
	{START_BLE_LIVE_RAW_IMU_RECORDING, start_ble_live_rec_session, START_STOP_BLE_LIVE_RAW_IMU_FRAME_LEN},
	// CHEKR_CONT_REC
	{START_STOP_RAW_DATA_HARVESTING, start_stop_cont_rec_session, START_STOP_RAW_DATA_HARVESTING_FRAME_LEN},
	{GET_CONT_REC_SESSION_STATUS, get_cont_rec_session_status, GET_CONT_REC_SESSION_STATUS_FRAME_LEN},
	// {READ_CONT_REC_SESSION_DETAILS, read_cont_rec_session_details, READ_CONT_REC_SESSION_DETAILS_FRAME_LEN},
	{STORE_WIFI_CREDENTIALS, store_wifi_credentials, STORE_WIFI_CREDENTIALS_FRAME_LEN},
	{GET_WIFI_CREDENTIALS, get_wifi_credentials, GET_WIFI_CREDENTIALS_FRAME_LEN},
	// {READ_RAW_DATA_CHUNK, read_raw_data_chunk, READ_RAW_DATA_CHUNK_FRAME_LEN},
	// {DELETE_RAW_DATA_CHUNK, delete_raw_data_chunk, DELETE_RAW_DATA_CHUNK_FRAME_LEN},
	{DELETE_REC_SESSION, delete_recording_session, DELETE_REC_SESSION_FRAME_LEN},
	{READ_ACTIVITY_DATA_CHUNK, read_activity_data_chunk, READ_ACTIVITY_DATA_CHUNK_FRAME_LEN},
	{GET_WIFI_STATUS, get_wifi_status, GET_WIFI_STATUS_FRAME_LEN},
	{READ_ALL_SENSORS_DATA, read_all_sensors_data, READ_ALL_SENSORS_FRAME_LEN},
	{GET_WIFI_MAC_ADDR, get_wifi_mac_addr, GET_WIFI_MAC_ADDR_FRAME_LEN},
	{TEST_UPLOAD_TO_S3, test_upload_to_s3, TEST_UPLOAD_TO_S3_FRAME_LEN},
	// // CHEKR_CONT_REC
};

// commands
// TODO: split these out into separate files based on functionality
static int get_device_mac_addr(char *data, int len)
{
    (void)data;
    (void)len;
	// size_t count = 1;
	// bt_addr_le_t addr = {0};
	typedef struct __attribute__((__packed__)) {
		frame_format_header_t header;
		uint8_t ack;
		uint8_t mac_addr[6];
		uint16_t crc;
	} get_mac_addr_resp_t;

	get_mac_addr_resp_t resp = {
		.header.start_byte = SB_DEVICE_TO_MOBILE_APP,
		.header.frame_len = sizeof(get_mac_addr_resp_t),
		.header.frame_type = FT_REPORT,
		.header.cmd = GET_DEVICE_MAC_ADDR,
		resp.ack = ERR_NONE,
	};

    uint8_t bt_addr[6];
    rsi_bt_get_local_device_address(bt_addr);
    // app_log_info("Local Device Address from module: %02X:%02X:%02X:%02X:%02X:%02X\r\n",
    //             local_device_addr[0], local_device_addr[1], local_device_addr[2],
    //             local_device_addr[3], local_device_addr[4], local_device_addr[5]);
    memcpy(resp.mac_addr, bt_addr, sizeof(resp.mac_addr));
	// resp.mac_addr[0] = bt_addr[0];
    // resp.mac_addr[1] = bt_addr[1];
    // resp.mac_addr[2] = bt_addr[2];
    // resp.mac_addr[3] = bt_addr[3];
    // resp.mac_addr[4] = bt_addr[4];
    // resp.mac_addr[5] = bt_addr[5];

	resp.crc = utils_crc16_modbus((const uint8_t *)&resp, sizeof(resp) - sizeof(uint16_t));
	write_to_central((uint8_t *)&resp, sizeof(resp));

	return 0;
}

static int get_device_system_info(char *data, int len)
{
	(void)data;
	(void)len;
	typedef struct __attribute__((__packed__)) {
		frame_format_header_t header;
		uint8_t ack;
		uint8_t boot_major;
		uint8_t boot_minor;
		uint8_t boot_patch;
		uint8_t app_fw_major;
		uint8_t app_fw_minor;
		uint8_t app_fw_patch;
		uint8_t pcba_major;
		uint8_t pcba_minor;
		uint8_t pcba_patch;
		uint8_t device_name[6];
		uint8_t device_model;
		uint8_t mfg_code;
		uint8_t factory_code;
		uint8_t mfg_date[4];
		uint8_t serial_num[8];
		uint8_t reserved[11];
		uint16_t crc;
	} get_device_info_resp_t;

	get_device_info_resp_t resp = {
		.header.start_byte = SB_DEVICE_TO_MOBILE_APP,
		.header.frame_len = sizeof(get_device_info_resp_t),
		.header.frame_type = FT_REPORT,
		.header.cmd = GET_DEVICE_SYSTEM_INFO,
		.ack = ERR_NONE,

		.app_fw_major = CATCOLLAR_APPLICATION_MAJOR_VERSION,
		.app_fw_minor = CATCOLLAR_APPLICATION_MINOR_VERSION,
		.app_fw_patch = CATCOLLAR_APPLICATION_PATCH_VERSION,

		.pcba_major = PCBA_MAJOR,
		.pcba_minor = PCBA_MINOR,
		.pcba_patch = PCBA_PATCH,

		.device_name = {'t', 'r', 'a', 'k', 'r', '1'},
		.device_model = DEVICE_MODEL,
		.mfg_code = MFG_CODE,
		.factory_code = FACTORY_CODE,
		.mfg_date = {0x65, 0x2f, 0x1b, 0xc9} // todays date - Big Endian?
	};
	// skip 'NDC' in name
	memcpy(resp.serial_num, ble_get_local_name() + 3, sizeof(resp.serial_num));

	resp.crc = utils_crc16_modbus((const uint8_t *)&resp, sizeof(resp) - sizeof(uint16_t));
	write_to_central((uint8_t *)&resp, sizeof(resp));

	return 0;
}

static int get_user_info(char *data, int len)
{
    (void)data;
    (void)len;
	return 0;
}

static int set_dog_collar_position(char *data, int len)
{
	(void)len;
	typedef struct __attribute__((__packed__)) {
		frame_format_header_t header;
		uint8_t position;
		uint16_t crc;
	} set_dog_collar_pos_t;

	set_dog_collar_pos_t *pos = (set_dog_collar_pos_t *)data;
	app_log_debug("set position to %d\r\n", pos->position);

	// TODO: what do we do with position?

	// send response
	typedef struct __attribute__((__packed__)) {
		frame_format_header_t header;
		uint8_t ack;
		uint8_t reserved;
		uint16_t crc;
	} set_dog_collar_pos_resp_t;

	set_dog_collar_pos_resp_t resp = {
		.header.start_byte = SB_DEVICE_TO_MOBILE_APP,
		.header.frame_len = sizeof(set_dog_collar_pos_resp_t),
		.header.frame_type = FT_REPORT,
		.header.cmd = SET_DOG_COLLAR_POSITION,
		.ack = ERR_NONE,
	};

	resp.crc = utils_crc16_modbus((const uint8_t *)&resp, sizeof(resp) - sizeof(uint16_t));
	write_to_central((uint8_t *)&resp, sizeof(resp));
	return 0;
}

static int set_dog_size(char *data, int len)
{
    (void)len;
	typedef struct __attribute__((__packed__)) {
		frame_format_header_t header;
		uint8_t size;
		uint16_t crc;
	} set_dog_size_t;

	set_dog_size_t *p = (set_dog_size_t *)data;
	pet_size_t size = p->size;
	//ml_set_dog_size(size);

	app_log_debug("set size to %d\r\n", size);

	// send response
	typedef struct __attribute__((__packed__)) {
		frame_format_header_t header;
		uint8_t ack;
		uint16_t crc;
	} set_dog_size_resp_t;

	set_dog_size_resp_t resp = {
		.header.start_byte = SB_DEVICE_TO_MOBILE_APP,
		.header.frame_len = sizeof(set_dog_size_resp_t),
		.header.frame_type = FT_REPORT,
		.header.cmd = SET_DOG_SIZE,
		.ack = ERR_NONE,
	};

	resp.crc = utils_crc16_modbus((const uint8_t *)&resp, sizeof(resp) - sizeof(uint16_t));
	write_to_central((uint8_t *)&resp, sizeof(resp));
	return 0;
}

static int get_epoch_rtc(char *data, int len)
{
    (void)data;
    (void)len;
	typedef struct __attribute__((__packed__)) {
		frame_format_header_t header;
		uint8_t ack;
		uint8_t time[8];
		uint16_t crc;
	} get_epoch_time_resp_t;

	get_epoch_time_resp_t resp = {
		.header.start_byte = SB_DEVICE_TO_MOBILE_APP,
		.header.frame_len = sizeof(get_epoch_time_resp_t),
		.header.frame_type = FT_REPORT,
		.header.cmd = GET_EPOCH_RTC,
		.ack = ERR_NONE,
	};

	uint64_t currentmillis = sys_cpu_to_be64(get_unix_timestamp());
	memcpy(resp.time, &currentmillis, sizeof(currentmillis));

	resp.crc = utils_crc16_modbus((const uint8_t *)&resp, sizeof(resp) - sizeof(uint16_t));
	write_to_central((uint8_t *)&resp, sizeof(resp));

	return 0;
}
static int set_epoch_rtc(char *data, int len)
{
    (void)len;
	typedef struct __attribute__((__packed__)) {
		frame_format_header_t header;
		uint64_t time;
		uint16_t crc;
	} set_epoch_time_t;

	set_epoch_time_t *t = (set_epoch_time_t *)data;

    uint64_t currentmillis = sys_be64_to_cpu(t->time);
	int epoch_sync_status = 1;
    // time_t seconds = currentmillis / 1000;
	// app_log_info("Current time in seconds: %ld\r\n", (long)seconds);
    // uint32_t milliseconds = currentmillis % 1000;
    // struct tm *timeinfo = gmtime(&seconds); // UTC 时间
    // if (timeinfo != NULL) {
    //     app_log_debug("UTC time: %04d-%02d-%02d %02d:%02d:%02d.%03d\r\n",
    //                  timeinfo->tm_year + 1900, timeinfo->tm_mon + 1, timeinfo->tm_mday,
    //                  timeinfo->tm_hour, timeinfo->tm_min, timeinfo->tm_sec, milliseconds);
    //     // 对于北京时间（UTC+8），添加时区偏移
    //     time_t beijing_seconds = seconds + 8 * 3600;
    //     struct tm *beijing_timeinfo = gmtime(&beijing_seconds); // 调整时区
    //     app_log_debug("Beijing time: %04d-%02d-%02d %02d:%02d:%02d.%03d\r\n",
    //                  beijing_timeinfo->tm_year + 1900, beijing_timeinfo->tm_mon + 1, beijing_timeinfo->tm_mday,
    //                  beijing_timeinfo->tm_hour, beijing_timeinfo->tm_min, beijing_timeinfo->tm_sec, milliseconds);
    // } else {
    //     app_log_error("Failed to convert time\r\n");
    // }


	// struct timespec ts;
	// ts.tv_sec = currentmillis / 1000;
	// ts.tv_nsec = (currentmillis % 1000) * 1000000;
	// int ret = clock_settime(CLOCK_REALTIME, &ts);
	// if (ret != 0) {
	// 	app_log_error("Failed to set system time: ret=%d\r\n", ret);
	// 	// FIXME: goto out with .ack ERR set
	// 	return -1;
	// } else {
	// 	app_log_debug("set clock to %lu\r\n", currentmillis);
	// }

	// 4. 设置系统时间
	if (set_unix_timestamp(currentmillis) != 0){
		epoch_sync_status = 2;
	}

	// send response
	typedef struct __attribute__((__packed__)) {
		frame_format_header_t header;
		uint8_t ack;
		uint8_t sync_status;
		uint16_t crc;
	} set_epoch_time_resp_t;

	set_epoch_time_resp_t resp = {
		.header.start_byte = SB_DEVICE_TO_MOBILE_APP,
		.header.frame_len = sizeof(set_epoch_time_resp_t),
		.header.frame_type = FT_REPORT,
		.header.cmd = SET_EPOCH_RTC,
		.ack = ERR_NONE,
		.sync_status = epoch_sync_status,
	};

	resp.crc = utils_crc16_modbus((const uint8_t *)&resp, sizeof(resp) - sizeof(uint16_t));
	write_to_central((uint8_t *)&resp, sizeof(resp));
    return 0;
}


static int start_stop_raw_data_harvesting(char *data, int len)
{
    (void)data;
    (void)len;
	return 0;
}

static int start_stop_activity_data_harvesting(char *data, int len)
{
    (void)data;
    (void)len;
	return 0;
}

static int start_stop_periodic_dashboard_status_info(char *data, int len)
{
    (void)len;
	typedef struct __attribute__((__packed__)) {
		frame_format_header_t header;
		dashboard_ctrl_t start_stop_once;
		uint8_t interval;
		uint16_t crc;
	} ble_periodic_dashboard_set_t;

	ble_periodic_dashboard_set_t *dash = (ble_periodic_dashboard_set_t *)data;
	dashboard_ctrl(dash->start_stop_once, dash->interval);

	return 0;
}

// ble_status_show and ble_connected_show look idential from the spec
static int ble_status_show(char *data, int len)
{
    (void)data;
    (void)len;
	typedef struct __attribute__((__packed__)) {
		frame_format_header_t header;
		uint8_t ack;
		uint8_t reserved;
		uint16_t crc;
	} ble_status_show_resp_t;

	ble_status_show_resp_t resp = {
		.header.start_byte = SB_DEVICE_TO_MOBILE_APP,
		.header.frame_len = sizeof(ble_status_show_resp_t),
		.header.frame_type = FT_REPORT,
		.header.cmd = BLE_STATUS_SHOW,
		.ack = ERR_NONE,
	};

	resp.crc = utils_crc16_modbus((const uint8_t *)&resp, sizeof(resp) - sizeof(uint16_t));
	write_to_central((uint8_t *)&resp, sizeof(resp));
	return 0;
}

static int ble_connected_show(char *data, int len)
{
    (void)data;
    (void)len;
	typedef struct __attribute__((__packed__)) {
		frame_format_header_t header;
		uint8_t ack;
		uint8_t reserved;
		uint16_t crc;
	} ble_status_show_resp_t;

	ble_status_show_resp_t resp = {
		.header.start_byte = SB_DEVICE_TO_MOBILE_APP,
		.header.frame_len = sizeof(ble_status_show_resp_t),
		.header.frame_type = FT_REPORT,
		.header.cmd = BLE_CONNECTED_SHOW,
		.ack = ERR_NONE,
	};

	resp.crc = utils_crc16_modbus((const uint8_t *)&resp, sizeof(resp) - sizeof(uint16_t));
	write_to_central((uint8_t *)&resp, sizeof(resp));
	return 0;
}

static int factory_reset(char *data, int len)
{
    (void)data;
    (void)len;
	typedef struct __attribute__((__packed__)) {
		frame_format_header_t header;
		uint8_t ack;
		uint8_t reserved;
		uint16_t crc;
	} ble_factory_reset_resp_t;

	ble_factory_reset_resp_t resp = {
		.header.start_byte = SB_DEVICE_TO_MOBILE_APP,
		.header.frame_len = sizeof(ble_factory_reset_resp_t),
		.header.frame_type = FT_REPORT,
		.header.cmd = CAT_FACTORY_RESET,
		.ack = ERR_NONE,
	};

	resp.crc = utils_crc16_modbus((const uint8_t *)&resp, sizeof(resp) - sizeof(uint16_t));
	write_to_central((uint8_t *)&resp, sizeof(resp));

	// TODO: what do we do for factory reset?
	return 0;
}

static int reboot(char *data, int len)
{
    (void)data;
    (void)len;
	typedef struct __attribute__((__packed__)) {
		frame_format_header_t header;
		uint8_t ack;
		uint8_t reserved;
		uint16_t crc;
	} ble_reboot_resp_t;

	ble_reboot_resp_t resp = {
		.header.start_byte = SB_DEVICE_TO_MOBILE_APP,
		.header.frame_len = sizeof(ble_reboot_resp_t),
		.header.frame_type = FT_REPORT,
		.header.cmd = REBOOT,
		.ack = ERR_NONE,
	};

	resp.crc = utils_crc16_modbus((const uint8_t *)&resp, sizeof(resp) - sizeof(uint16_t));
	write_to_central((uint8_t *)&resp, sizeof(resp));
    //TODO: reboot
	// sys_reboot(SYS_REBOOT_COLD);
	return 0;
}

static int system_alarm_status_notif(char *data, int len)
{
    (void)data;
    (void)len;
	return 0;
}

static int system_general_notif(char *data, int len)
{
    (void)data;
    (void)len;
	return 0;
}

static int read_raw_rec_session_data(char *data, int len)
{
    (void)data;
    (void)len;
	return 0;
}

static int read_activity_rec_session_data(char *data, int len)
{
    (void)data;
    (void)len;
	return 0;
}

static int read_device_log_info(char *data, int len)
{
    (void)data;
    (void)len;
	return 0;
}

static int get_wifi_mac_addr(char *data, int len)
{
	(void)data;
	(void)len;

	typedef struct __attribute__((__packed__)) {
		frame_format_header_t header;
		uint8_t ack;
		uint8_t wifi_mac_addr[6];
		uint16_t crc;
	} get_wifi_mac_addr_resp_t;

	get_wifi_mac_addr_resp_t resp = {
		.header.start_byte = SB_DEVICE_TO_MOBILE_APP,
		.header.frame_len = sizeof(get_wifi_mac_addr_resp_t),
		.header.frame_type = FT_REPORT,
		.header.cmd = GET_WIFI_MAC_ADDR,
		.ack = ERR_NONE,
	};

	// BLE-only mode: WiFi is disabled, return BLE MAC address instead
	uint8_t bt_addr[6];
	rsi_bt_get_local_device_address(bt_addr);
	memcpy(resp.wifi_mac_addr, bt_addr, sizeof(resp.wifi_mac_addr));
	app_log_info("Device MAC (BLE): %02X:%02X:%02X:%02X:%02X:%02X\r\n",
	             bt_addr[0], bt_addr[1], bt_addr[2],
	             bt_addr[3], bt_addr[4], bt_addr[5]);

	resp.crc = utils_crc16_modbus((const uint8_t *)&resp, sizeof(resp) - sizeof(uint16_t));
	write_to_central((uint8_t *)&resp, sizeof(resp));

	return 0;
}

static int read_dashboard_info(char *data, int len)
{
    (void)data;
    (void)len;
	dashboard_response();
	return 0;
}

// #ifndef CHEKR_CONT_REC
void notify_tocentral(uint8_t *data, int len)
{
    (void)data;
    (void)len;
	// if (notify_enable) {
	// 	bt_gatt_notify(NULL, &chekr_service.attrs[1], data, len);
	// }
}
// #endif

// 0x1c
static int store_wifi_credentials(char *data, int len)
{
    (void)len;
	typedef struct __attribute__((__packed__)) {
		frame_format_header_t header;
		uint8_t wifi_ssid_length;
		uint8_t wifi_ssid[20];
		uint8_t wifi_password_length;
		uint8_t wifi_password[20];
		uint16_t crc;
	} store_wifi_cred_size_t;

	store_wifi_cred_size_t *p = (store_wifi_cred_size_t *)data;
	char ssid[21] = {0};
    char password[21] = {0};

	int ssid_start_index = 20 - p->wifi_ssid_length;
    memcpy(ssid, &p->wifi_ssid[ssid_start_index], p->wifi_ssid_length);
    ssid[p->wifi_ssid_length] = '\0';

	int password_start_index = 20 - p->wifi_password_length;
    memcpy(password, &p->wifi_password[password_start_index], p->wifi_password_length);
    password[p->wifi_password_length] = '\0';

	app_log_debug("Received WiFi credentials (BLE-only mode, not connecting) - SSID: %s\r\n", ssid);

	// Store credentials but don't trigger WiFi connection (BLE-only mode)
	storage_save_wifi_credentials(ssid, password);
	// wifi_app_set_event(WIFI_EVENT_STA_RECONNECT);  // Disabled in BLE-only mode

	// send response
	typedef struct __attribute__((__packed__)) {
		frame_format_header_t header;
		uint8_t ack;
		uint8_t status;
		uint16_t crc;
	} store_wifi_cred_resp_t;

	store_wifi_cred_resp_t resp = {
		.header.start_byte = SB_DEVICE_TO_MOBILE_APP,
		.header.frame_len = sizeof(store_wifi_cred_resp_t),
		.header.frame_type = FT_REPORT,
		.header.cmd = STORE_WIFI_CREDENTIALS,
		.ack = ERR_NONE,
		.status = SYNC_SUCCESS,
	};

	resp.crc = utils_crc16_modbus((const uint8_t *)&resp, sizeof(resp) - sizeof(uint16_t));
	write_to_central((uint8_t *)&resp, sizeof(resp));
	return 0;
}

static int get_wifi_credentials(char *data, int len)
{
	(void)data;
	(void)len;

	char ssid[21] = {0};
    char password[21] = {0};

	storage_get_wifi_credentials(ssid, password);
	// BLE-only mode: WiFi is always disconnected
	uint8_t wifi_status = WIFI_DISCONNECTED;

	app_log_debug("WiFi credentials (BLE-only mode) - SSID: %s(%d), Password: %s(%d), status: Disconnected\r\n",
		ssid, (int)strlen(ssid), password, (int)strlen(password));

	// send response
	typedef struct __attribute__((__packed__)) {
		frame_format_header_t header;
		uint8_t ack;
		uint8_t wifi_ssid_length;
		uint8_t wifi_ssid[20];
		uint8_t wifi_password_length;
		uint8_t wifi_password[20];
		uint8_t wifi_connect_status;
		uint16_t crc;
	} get_wifi_cred_resp_t;

	get_wifi_cred_resp_t resp = {
		.header.start_byte = SB_DEVICE_TO_MOBILE_APP,
		.header.frame_len = sizeof(get_wifi_cred_resp_t),
		.header.frame_type = FT_REPORT,
		.header.cmd = GET_WIFI_CREDENTIALS,
		.ack = ERR_NONE,
		.wifi_ssid_length = strlen(ssid),
		.wifi_password_length = strlen(password),
		.wifi_connect_status = wifi_status,
	};

	int ssid_padding = 20 - resp.wifi_ssid_length;
    memset(resp.wifi_ssid, 0, 20);
    memcpy(&resp.wifi_ssid[ssid_padding], ssid, resp.wifi_ssid_length);

    int pwd_padding = 20 - resp.wifi_password_length;
    memset(resp.wifi_password, 0, 20);
    memcpy(&resp.wifi_password[pwd_padding], password, resp.wifi_password_length);

	resp.crc = utils_crc16_modbus((const uint8_t *)&resp, sizeof(resp) - sizeof(uint16_t));
	write_to_central((uint8_t *)&resp, sizeof(resp));
	return 0;
}
static int get_wifi_status(char *data, int len)
{
	(void)data;
	(void)len;

	char ssid[21] = {0};
    char password[21] = {0};

	storage_get_wifi_credentials(ssid, password);
	// BLE-only mode: WiFi is always disconnected
	uint8_t wifi_status = WIFI_DISCONNECTED;
	int32_t wifi_rssi_value = 0;  // No RSSI in BLE-only mode

	app_log_debug("WiFi status (BLE-only mode) - SSID: %s(%d), status: Disconnected, RSSI: 0\r\n",
		ssid, (int)strlen(ssid));

	// send response
	typedef struct __attribute__((__packed__)) {
		frame_format_header_t header;
		uint8_t ack;
		uint8_t wifi_ssid_length;
		uint8_t wifi_ssid[20];
		uint8_t wifi_connect_status;
		uint8_t intenet_connect_status;
		int32_t wifi_rssi;
		uint8_t reserved_1;
		uint8_t reserved_2;
		uint16_t crc;
	} get_wifi_status_resp_t;

	get_wifi_status_resp_t resp = {
		.header.start_byte = SB_DEVICE_TO_MOBILE_APP,
		.header.frame_len = sizeof(get_wifi_status_resp_t),
		.header.frame_type = FT_REPORT,
		.header.cmd = GET_WIFI_STATUS,
		.ack = ERR_NONE,
		.wifi_ssid_length = strlen(ssid),
		.wifi_connect_status = wifi_status,
		.intenet_connect_status = wifi_status,
		.wifi_rssi = wifi_rssi_value,
		.reserved_1 = 0,
		.reserved_2 = 0,
	};

	int ssid_padding = 20 - resp.wifi_ssid_length;
    memset(resp.wifi_ssid, 0, 20);
    memcpy(&resp.wifi_ssid[ssid_padding], ssid, resp.wifi_ssid_length);

	resp.crc = utils_crc16_modbus((const uint8_t *)&resp, sizeof(resp) - sizeof(uint16_t));
	write_to_central((uint8_t *)&resp, sizeof(resp));
	return 0;
}

// 测试上传数据到S3预签名URL
static int test_upload_to_s3(char *data, int len)
{
	(void)data;
	(void)len;

	app_log_info("=== Test Upload to S3 Command Received ===\r\n");

	// CSV格式预签名URL测试
	// 注意: 这个URL会在2025年1月3日过期,如需测试请重新生成
	// 生成命令: python test_s3_presigned_url.py (选择选项1: CSV格式)
	const char *presigned_url =
		"https://catcollar-file.s3.amazonaws.com/sensor-data/test-device/test_20251103_031041.csv?"
		"AWSAccessKeyId=AKIA6ODUZCUE5KRVK7Y5&"
		"Signature=h2mL6u5KdGVDGoUXVYc6lTGUZKs%3D&"
		"content-type=text%2Fcsv&"
		"x-amz-server-side-encryption=AES256&"
		"Expires=1762182642";

	// 动态构建当前录制会话的文件路径
	// ses_uid_str 是在 chekr_record.c 中定义的全局变量,存储当前录制会话的UID
	extern char ses_uid_str[17];  // 8 bytes * 2 hex chars + null terminator
	char file_path[64];
	snprintf(file_path, sizeof(file_path), "/cat/%s.imu", ses_uid_str);

	app_log_info("Dynamic file path: %s (UID: %s)\r\n", file_path, ses_uid_str);

	// 上传格式选择
	// 方式1: 二进制格式 (最快, 9秒, 内存800字节) - 需要application/octet-stream的预签名URL
	// 方式2: CSV格式 (可读, 15秒, 内存768字节) - 需要text/csv的预签名URL

	#define UPLOAD_FORMAT_BINARY 0
	#define UPLOAD_FORMAT_CSV    1

	// 当前使用CSV格式测试 (预签名URL的content-type=text/csv)
	uint8_t upload_format = UPLOAD_FORMAT_CSV;
	app_log_info("Testing CSV format upload (Content-Type: text/csv)\r\n");

	sl_status_t status;

	if (upload_format == UPLOAD_FORMAT_CSV) {
	
		status = presigned_url_upload_imu_as_csv(presigned_url, file_path, 0);//aws s3 CA证书索引0
		
	} else {
		// 二进制格式: 最快,最小,上传时间约9秒
		app_log_info("Upload format: Binary (fastest)\r\n");
		status = presigned_url_upload_file(presigned_url, file_path, 0);//aws s3 CA证书索引0
	}

	// 发送响应
	typedef struct __attribute__((__packed__)) {
		frame_format_header_t header;
		uint8_t ack;
		uint8_t upload_status;  // 0: 失败, 1: 成功
		uint16_t crc;
	} test_upload_s3_resp_t;

	test_upload_s3_resp_t resp = {
		.header.start_byte = SB_DEVICE_TO_MOBILE_APP,
		.header.frame_len = sizeof(test_upload_s3_resp_t),
		.header.frame_type = FT_REPORT,
		.header.cmd = TEST_UPLOAD_TO_S3,
		.ack = ERR_NONE,
		.upload_status = (status == SL_STATUS_OK) ? 1 : 0,
	};

	resp.crc = utils_crc16_modbus((const uint8_t *)&resp, sizeof(resp) - sizeof(uint16_t));
	write_to_central((uint8_t *)&resp, sizeof(resp));

	if (status == SL_STATUS_OK) {
		app_log_info("Test file upload to S3 successful!\r\n");
	} else {
		app_log_error("Test file upload to S3 failed with status: 0x%lX\r\n", status);
	}

	return 0;
}

///=======================================================================
///=======================================================================
#ifdef USE_QUEUE_FOR_BLE_DATA_PARSE
QueueHandle_t bluetooth_data_queue = NULL;
#endif

static void command_parse_work_handler(void *params)
{
    (void)params;

    while(1)
    {
#ifdef USE_MUTEX_FOR_BLE_DATA_PARSE
		ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
		if (xSemaphoreTake(shared_buffer_mutex, portMAX_DELAY) == pdTRUE)
		{
			frame_format_header_t *header = (frame_format_header_t *)command_buffer.data;
#endif

#ifdef USE_QUEUE_FOR_BLE_DATA_PARSE
		CommandBufferT command_buffer;
        if(xQueueReceive(bluetooth_data_queue, (void *)&command_buffer, 5 / portTICK_RATE_MS) == pdPASS)
		{
            frame_format_header_t *header = (frame_format_header_t *)command_buffer.data;
#endif
            // some basic checks
            if (header->start_byte != SB_MOBILE_APP_TO_DEVICE) {
                app_log_error("invalid start byte: %02x\r\n", header->start_byte);
                // FIXME: report Invalid Start byte
                // return;
            }
            
            uint8_t frame_len = header->frame_len;

            if (frame_len != command_buffer.len) {
                app_log_error("frame length mismatch: received %d, expected %d\r\n", command_buffer.len, frame_len);
                // FIXME: report Length is not matching
                // return;
            }

            // TODO: verify crc endianess, verify it includes entire frame
            uint16_t req_crc = *(uint16_t *)(command_buffer.data + (command_buffer.len - 2));
            uint16_t calc_crc = utils_crc16_modbus(command_buffer.data, command_buffer.len - sizeof(uint16_t));
            if (calc_crc != req_crc) {
                app_log_error("invalid crc: request=%04x, calc=%04x\r\n", req_crc, calc_crc);
                // FIXME: report Invalid Checksum
                // return;
            }

            // app_log_info("processing command: %d\r\n", header->cmd);

            // jump to command if defined
            for (unsigned int i = 0; i < sizeof(command_jump_table) / sizeof(cmd_jump_entry_t); i++) {
                commands_list_t command = command_jump_table[i].command;
                command_funcp_t func = command_jump_table[i].func;
                uint8_t expected_frame_len = command_jump_table[i].frame_len;

                if (header->cmd == command && func) {

                    if (expected_frame_len != command_buffer.len) {
                        app_log_error("jump table frame length mismatch: received %d, expected ""%d\r\n",
                            command_buffer.len, expected_frame_len);
                        // FIXME: report Length is not matching
                        // return;
                    }

                    app_log_debug("calling func for command: 0x%02x\r\n", command);
                    func((char *)command_buffer.data, command_buffer.len);
					break;
                    // return;
                }
            }
            // app_log_warning("command not defined: %d\r\n", header->cmd);
            // FIXME: report Unrecognized Command
#ifdef USE_MUTEX_FOR_BLE_DATA_PARSE
			xSemaphoreGive(shared_buffer_mutex);
#endif
        }
    }
}

static bool enter_bt_parse_task_flag = false;
#define TASK_CMD_PARSE_DATA_STACK_SIZE   2048
static StackType_t ble_parse_data_TaskStack[TASK_CMD_PARSE_DATA_STACK_SIZE];
static StaticTask_t ble_parse_data_TaskHandle;

CommandBufferT command_buffer;
SemaphoreHandle_t shared_buffer_mutex;
TaskHandle_t ble_parse_task_handle = NULL;

void ble_data_parse_task_init(void)
{
    if (enter_bt_parse_task_flag == false){
        enter_bt_parse_task_flag = true;
#ifdef USE_QUEUE_FOR_BLE_DATA_PARSE
        bluetooth_data_queue = xQueueCreate(5, sizeof(CommandBufferT));
        if(bluetooth_data_queue == NULL) {
            app_log_error("Failed to create bluetooth_data_queue\r\n");
            return;
        }
        app_log_info("bluetooth_data_queue created successfully\r\n");
#endif
#ifdef USE_MUTEX_FOR_BLE_DATA_PARSE
        shared_buffer_mutex = xSemaphoreCreateMutex();
        if(shared_buffer_mutex == NULL) {
            app_log_error("Failed to create bluetooth_data_mutex\r\n");
            return;
        }
        app_log_info("bluetooth_data_mutex created successfully\r\n");
#endif
        ble_parse_task_handle = xTaskCreateStatic(
            command_parse_work_handler,           // 任务函数
            "command_parse_work_handler",         // 任务名称
            TASK_CMD_PARSE_DATA_STACK_SIZE,       // 堆栈大小
            NULL,                                 // 任务参数
            osPriorityNormal7,                    // 任务优先级 configMAX_PRIORITIES
            ble_parse_data_TaskStack,      // 静态任务堆栈
            &ble_parse_data_TaskHandle     // 静态任务控制块
            );
        if (ble_parse_task_handle == NULL)
        {
            app_log_error("Failed to create command_parse_work_handler\r\n");
#ifdef USE_QUEUE_FOR_BLE_DATA_PARSE
            vQueueDelete(bluetooth_data_queue);
#endif
#ifdef USE_MUTEX_FOR_BLE_DATA_PARSE
			vSemaphoreDelete(shared_buffer_mutex);
#endif
            return;
        }
        app_log_info("command_parse_work_handler created successfully\r\n");
    }
}

void ble_data_parse_task_delete(void)
{
	app_log_debug("ble_parse_task_delete\r\n");
	if (enter_bt_parse_task_flag == true){
		enter_bt_parse_task_flag = false;
#ifdef USE_QUEUE_FOR_BLE_DATA_PARSE
		if (bluetooth_data_queue != NULL){
			vQueueDelete(bluetooth_data_queue);		 //删除蓝牙数据接收队列
		}
#endif
#ifdef USE_MUTEX_FOR_BLE_DATA_PARSE
		if (shared_buffer_mutex != NULL){
			vSemaphoreDelete(shared_buffer_mutex);	 //删除蓝牙数据接收队列
			shared_buffer_mutex = NULL;
		}
#endif
		ble_parse_task_handle = NULL;
	}
}

void command_single_test_handler()
{
    // uint8_t cmd_0x10_start_data[] = {
	// 	0x01, 0x0F, 0xF1, //帧头
	// 	0x10, 			  //命令码
	// 	0x01, 			  //开始/停止记录
	// 	0x00, 0x00, 0x01, 0x99, 0x59, 0x79, 0xDA, 0x23	//时间戳uid，作为文件名 
	// 	};
	// start_stop_rec_session((char *)cmd_0x10_start_data, sizeof(cmd_0x10_start_data));

	// uint8_t cmd_0x11_start_data[] = {
	// 	0x01, 0x0F, 0xF1, //帧头
	// 	0x11, 			  //命令码
	// 	0x00, 0x00, 0x01, 0x99, 0x40, 0xD0, 0x3F, 0x5B,	//session id
	// 	0x00 			  //Reserved
	// 	};
	// read_rec_session_details_raw_imu((char *)cmd_0x11_start_data, sizeof(cmd_0x11_start_data));

	// uint8_t cmd_0x06_start_data[] = {
	// 	0x01, 0x0E, 0xF1, //帧头
	// 	0x06, 			  //命令码
	// 	0x00, 0x00, 0x01, 0x99, 0x40, 0xD0, 0x3F, 0x5B	//时间戳uid，作为文件名 00 00 01 99 40 D0 3F 5B 70 8B
	// 	};
	// set_epoch_rtc((char *)cmd_0x06_start_data, sizeof(cmd_0x06_start_data));

	// uint8_t cmd_0x1c_start_data[] = {
	// 	0x01, 0x30, 0xF1, //帧头
	// 	0x1C, 			  //命令码
	// 	0x06, 			  //SSID长度
	// 	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x63, 0x6F, 0x6F, 0x70, 0x65, 0x72,  //ssid
	// 	0x08, 			  //PWD长度
	// 	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x31, 0x32, 0x33, 0x34, 0x38, 0x38, 0x38, 0x38,	 //pwd
	// 	};
	// store_wifi_credentials((char *)cmd_0x1c_start_data, sizeof(cmd_0x1c_start_data));

	// uint8_t cmd_0x1d_start_data[] = {
	// 	0x01, 0x07, 0xF1, //帧头
	// 	0x1D, 			  //命令码
	// 	0x00 			  //Reserved
	// 	};
	// get_wifi_credentials((char *)cmd_0x1d_start_data, sizeof(cmd_0x1d_start_data));

	// uint8_t cmd_0x24_start_data[] = {
	// 	0x01, 0x07, 0xF1, //帧头
	// 	0x24, 			  //命令码
	// 	0x00 			  //Reserved
	// 	};
	// get_wifi_status((char *)cmd_0x24_start_data, sizeof(cmd_0x24_start_data));

	// /// 开始或停止记录会话  01 0F F1 10 01 00 00 01 99 39 46 98 37 16 C4
	// /// 第3个字节 10 命令码
	// /// 第4个字节 01 开始记录 00 停止记录
	// /// 第5-8个字节 00 00 01 99 39 46 98 37时间戳uid，作为文件名
	// /// 第9-10个字节 16 C4 CRC校验
	// uint8_t cmd_0x10_start_data[] = {
		// 	0x01, 0x0F, 0x10, //帧头
		// 	0x01, 	
		// 	0x00, 0x00, 0x01, 0x99, 0x59, 0x46, 0x74, 0x37
		// };
	// read_rec_session_details_activity((char *)cmd_0x10_start_data, sizeof(cmd_0x10_start_data));
	app_log_debug("command_single_test_handler\r\n");

}
void command_double_test_handler() 
{
	// uint8_t cmd_0x1c_start_data[] = {
	// 	0x01, 0x30, 0xF1, //帧头
	// 	0x1C, 			  //命令码
	// 	0x06, 			  //SSID长度
	// 	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x63, 0x6F, 0x6F, 0x70, 0x65, 0x72,  //ssid
	// 	0x08, 			  //PWD长度
	// 	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x31, 0x32, 0x33, 0x34, 0x38, 0x38, 0x38, 0x38,	 //pwd
	// 	};
	// store_wifi_credentials((char *)cmd_0x1c_start_data, sizeof(cmd_0x1c_start_data));

	app_log_debug("command_double_test_handler\r\n");
}
static int read_all_sensors_data(char *data, int len)
{
	(void)data;
	(void)len;

	typedef struct __attribute__((__packed__)) {
		frame_format_header_t header;
		uint8_t ack;
		uint64_t timestamp;
		// LSM6DSV data (accelerometer + gyroscope)
		int16_t accel_x, accel_y, accel_z;  // mg
		int32_t gyro_x, gyro_y, gyro_z;     // mdps
		// BMM350 data (magnetometer)
		int16_t mag_x, mag_y, mag_z;          // µT
		int16_t mag_temp;                     // °C
		// MLX90632 data (infrared temperature)
		double ambient_temp, object_temp;   // °C
		// SPA06 data (pressure sensor)
		int32_t pressure;                   // Pa
		int16_t spa_temp;                   // °C
		// System status
		uint8_t sensor_status;              // bit field for sensor availability
		uint16_t crc;
	} read_all_sensors_resp_t;

	read_all_sensors_resp_t resp = {
		.header.start_byte = SB_DEVICE_TO_MOBILE_APP,
		.header.frame_len = sizeof(read_all_sensors_resp_t),
		.header.frame_type = FT_REPORT,
		.header.cmd = READ_ALL_SENSORS_DATA,
		.ack = ERR_NONE,
		.sensor_status = 0,
	};

	// Get current timestamp
	resp.timestamp = sys_cpu_to_be64(get_unix_timestamp());

	// Read LSM6DSV (accelerometer + gyroscope)
	int16_t accelerometer[3];
	int32_t gyroscope[3];

	lsm6dsv_readdata(accelerometer, gyroscope);

	resp.accel_x = sys_cpu_to_be16(accelerometer[0]);
	resp.accel_y = sys_cpu_to_be16(accelerometer[1]);
	resp.accel_z = sys_cpu_to_be16(accelerometer[2]);
	resp.gyro_x = sys_cpu_to_be32(gyroscope[0]);
	resp.gyro_y = sys_cpu_to_be32(gyroscope[1]);
	resp.gyro_z = sys_cpu_to_be32(gyroscope[2]);
	resp.sensor_status |= 0x01; // LSM6DSV available

	// Read BMM350 (magnetometer)
  struct bmm350_mag_temp_data mag_temp_data;
  extern struct bmm350_dev dev;

  bmm350_set_powermode(BMM350_NORMAL_MODE, &dev);

  if (bmm350_get_compensated_mag_xyz_temp_data(&mag_temp_data, &dev) == BMM350_OK) {
      resp.mag_x = (int16_t)((mag_temp_data.x) * 10);
      resp.mag_y = (int16_t)((mag_temp_data.y) * 10);
      resp.mag_z = (int16_t)((mag_temp_data.z) * 10);
      resp.mag_temp = (int16_t)((mag_temp_data.temperature) * 10);
      resp.sensor_status |= 0x02; // BMM350 available
  } else {
      resp.mag_x = 0;
      resp.mag_y = 0;
      resp.mag_z = 0;
      resp.mag_temp = 250; // Default temperature
  }
	// Read MLX90632 (infrared temperature)
	static bool mlx90632_initialized = false;
	if (!mlx90632_initialized) {
		if (mlx90632_init() == SL_STATUS_OK) {
			mlx90632_initialized = true;
		}
	}

	double ambient_temp_local = 0.0;
	double object_temp_local = 0.0;
	if (mlx90632_initialized && mlx90632_measurment_cb(&ambient_temp_local, &object_temp_local) == SL_STATUS_OK) {
		resp.ambient_temp = ambient_temp_local;
		resp.object_temp = object_temp_local;
		resp.sensor_status |= 0x04; // MLX90632 available
	} else {
		resp.ambient_temp = 0.0;
		resp.object_temp = 0.0;
		mlx90632_initialized = false;
	}

	// Read SPA06 (pressure and temperature sensor)
	int32_t pressure_local = spa06_get_pressure();
	int16_t spa_temp_local = spa06_get_temperature();
	if (pressure_local != 0 || spa_temp_local != 0) {
		resp.pressure = sys_cpu_to_be32(pressure_local);
		resp.spa_temp = sys_cpu_to_be16(spa_temp_local);
		resp.sensor_status |= 0x08; // SPA06 available
	} else {
		resp.pressure = 0;
		resp.spa_temp = 0;
	}

	app_log_debug("All sensors data - Accel: [%d,%d,%d] mg, Gyro: [%ld,%ld,%ld] mdps, "
		"Mag: [%d,%d,%d] µT (%d °C), IR Temp: %.2f/%.2f °C, "
		"Pressure: %.3f hPa, SPA Temp: %.1f °C, Status: 0x%02x\r\n",
		accelerometer[0], accelerometer[1], accelerometer[2],
		gyroscope[0], gyroscope[1], gyroscope[2],
		resp.mag_x, resp.mag_y, resp.mag_z, resp.mag_temp,
		ambient_temp_local, object_temp_local,
		pressure_local / 1000.0f, spa_temp_local / 10.0f,
		resp.sensor_status);

	resp.crc = utils_crc16_modbus((const uint8_t *)&resp, sizeof(resp) - sizeof(uint16_t));
	write_to_central((uint8_t *)&resp, sizeof(resp));

	return 0;
}

void command_read_sensors_test_handler()
{
	uint8_t cmd_read_sensors_data[] = {
		0x01, 0x07, 0xF1, // 帧头
		READ_ALL_SENSORS_DATA, // 命令码
		0x00 // Reserved
	};

	// 计算CRC并添加到数据包末尾
	uint16_t crc = utils_crc16_modbus(cmd_read_sensors_data, sizeof(cmd_read_sensors_data));

	// 创建完整的数据包
	uint8_t complete_cmd[sizeof(cmd_read_sensors_data) + 2];
	memcpy(complete_cmd, cmd_read_sensors_data, sizeof(cmd_read_sensors_data));
	complete_cmd[sizeof(cmd_read_sensors_data)] = crc & 0xFF;
	complete_cmd[sizeof(cmd_read_sensors_data) + 1] = (crc >> 8) & 0xFF;

	read_all_sensors_data((char *)complete_cmd, sizeof(complete_cmd));

	app_log_debug("command_read_sensors_test_handler executed\r\n");
}


