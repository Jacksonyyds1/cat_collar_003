#ifndef __STORAGE_API_H__
#define __STORAGE_API_H__

#include <stdint.h>
#include "filesystem_port.h"

// 文件系统挂载点配置
#define MOUNT_POINT_CAT   "/cat"
#define PATH_CAT(...)     MOUNT_POINT_CAT"/"__VA_ARGS__

#define MAX_PATH_LEN (256)
#define MAX_OPEN_FILES (1)

// Flash存储：40个采样/record，减少写入频率（60Hz下每667ms写一次）
// 优化后: 40*34 = 1360 bytes + 12 bytes header = 1372 bytes per record
#define RAW_FRAMES_PER_RECORD_STORAGE  (40)

// 蓝牙传输：5个采样/包，符合RSI_BLE_MAX_DATA_LEN=230字节限制
// 40采样整除为8个包，每包5采样，无需特殊处理
// 包结构: 1(SOH) + 4(record_num) + 8(timestamp) + 5*34(data) + 2(CRC)
//       = 1 + 4 + 8 + 170 + 2 = 185 bytes < 230 bytes 
#define RAW_FRAMES_PER_RECORD_BLE      (5)

// 向后兼容：默认使用存储值
#define RAW_FRAMES_PER_RECORD          RAW_FRAMES_PER_RECORD_STORAGE

#define BLIP_SAMPLE_INTERVAL 	(50)

extern fs_mount_t fs_mount_cat;

// opaque type for handle, internal structure is hidden
// typedef struct file_data_t file_data_t;
typedef struct file_data_t *file_handle_t;

typedef struct __attribute__((__packed__)) {
	// IMU data (LSM6DSV)
	int16_t ax, ay, az;        // accelerometer [mg]           3*2 = 6 bytes
	int32_t gx, gy, gz;        // gyro [mdps]                  3*4 = 12 bytes

	// Magnetometer data (BMM350)
	int16_t mx, my, mz;        // magnetic field [0.1 uT]      3*2 = 6 bytes

	// Temperature sensors (MLX90632 infrared sensor)
	int16_t temp_object;       // MLX90632 object temp [0.01°C]    2 bytes
	int16_t temp_ambient;      // MLX90632 ambient temp [0.01°C]   2 bytes

	// Pressure sensor (SPA06)
	int32_t pressure;          // pressure [0.1 Pa]                4 bytes

	int16_t reserved;          // for future use / alignment       2 bytes
} raw_imu_data_frame_t;        // Total: 34 bytes per sample

// Flash存储结构：40个采样/record（减少写入频率）
// 优化后: 40*34 = 1360 bytes + 12 bytes header = 1372 bytes total
typedef struct __attribute__((__packed__)) {
	uint32_t record_num;										// 4 bytes
	uint64_t timestamp; // currentmillis						// 8 bytes
	raw_imu_data_frame_t raw_data[RAW_FRAMES_PER_RECORD];		// 40*34 = 1360 bytes
} raw_imu_record_t;

// 蓝牙传输结构：5个采样/包，符合230字节限制
// 完整包: 1(SOH) + 182(record_ble_t) + 2(CRC) = 185 bytes < 230 
typedef struct __attribute__((__packed__)) {
	uint32_t record_num;										// 4 bytes
	uint64_t timestamp; // currentmillis						// 8 bytes
	raw_imu_data_frame_t raw_data[RAW_FRAMES_PER_RECORD_BLE];	// 5*34 = 170 bytes
} raw_imu_record_ble_t;                                         // Total: 182 bytes

// typedef struct __attribute__((__packed__)) {
// 	uint8_t start_byte;
// 	uint8_t pred_class;
// 	float pred_probability;
// 	float pred_reps;
// 	uint32_t start_timestamp;
// 	uint32_t end_timestamp;
// 	float accel_mag_mean_val;
// 	float gyro_mag_mean_val;
// 	float accel_mag_sd_val;
// 	float gyro_mag_sd_val;
// } activity_data_frame_t;
typedef struct __attribute__((__packed__)) {
	uint64_t timestamp; // currentmillis
	raw_imu_data_frame_t raw_data[RAW_FRAMES_PER_RECORD];		// 40*34 = 1360 bytes
} activity_data_frame_t;

typedef struct __attribute__((__packed__)) {
	uint32_t record_num;
	activity_data_frame_t activity_data; // only one per frame
} activity_record_t;

int storage_init();
int delete_all_files();

// open a new file for writing.  returns file handle or NULL
file_handle_t storage_open_file(char *fname);
// close and save file
int storage_close_file(file_handle_t handle);

// raw IMU related interfaces
int storage_write_raw_imu_record(file_handle_t handle, raw_imu_record_t raw_record);
int storage_get_raw_imu_record_count(char *basename);

int storage_read_activity_record(char *basename, int record_number, activity_record_t *record);
int storage_get_activity_record_count(char *basename);
int storage_read_raw_imu_record(char *basename, int record_number, raw_imu_record_t *record);
// CHEKR_CONT_REC
int storage_delete_cont_rec_chunk_file(char *basename);

int storage_save_wifi_credentials(const char *ssid, const char *password);
int storage_get_wifi_credentials(char *ssid_buf, char *password_buf);

#endif // __STORAGE_APP_H__