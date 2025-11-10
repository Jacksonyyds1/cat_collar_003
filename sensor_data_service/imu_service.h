#ifndef IMU_SERVICE_H
#define IMU_SERVICE_H

#include <stdint.h>

// typedef enum { // IMU operation mode
// 	IMU_POLL_MODE = 0,
// 	IMU_INTERRUPT_MODE
// } imu_operation_mode_t;

// note: we're currently not supporting 1.875 or 7.5 Hz rates
typedef enum {
	IMU_ODR_0_HZ,
	IMU_ODR_15_HZ = 15,
	IMU_ODR_30_HZ = 30,
	IMU_ODR_60_HZ = 60,
	IMU_ODR_120_HZ = 120,
	IMU_ODR_240_HZ = 240,
	IMU_ODR_480_HZ = 480,
	IMU_ODR_960_HZ = 960,
	IMU_ODR_1920_HZ = 1920,
	IMU_ODR_3840_HZ = 3840,
	IMU_ODR_7680_HZ = 7680,
	IMU_ODR_MAX_HZ,
} output_data_rate_t;

typedef struct __attribute__((__packed__)) {
	uint64_t timestamp;
	uint32_t sample_count;

	// IMU data (LSM6DSV)
	int16_t ax, ay, az;        // accelerometer [mg]
	int32_t gx, gy, gz;        // gyro [mdps]

	// Magnetometer data (BMM350)
	int16_t mx, my, mz;        // magnetic field [0.1 uT]

	// Temperature sensors (MLX90632 infrared sensor)
	int16_t temp_object;       // MLX90632 object temp [0.01°C]
	int16_t temp_ambient;      // MLX90632 ambient temp [0.01°C]

	// Pressure sensor (SPA06)
	int32_t pressure;          // pressure [0.1 Pa]

	int16_t reserved;          // for future use
} imu_sample_t;

// typedef void imu_output_callback_function(imu_sample_t);
// typedef imu_output_callback_function* imu_output_cb_t;

typedef void (*imu_output_cb_t)(imu_sample_t output);


// extern TaskHandle_t imu_task_handle;
// extern volatile bool imu_task_running;
// extern uint32_t imu_sample_period_ms;

int imu_enable(output_data_rate_t rate, imu_output_cb_t callback);
int imu_get_trigger_count(void);
void imu_sensors_init(void);  // 初始化多传感器采集

#endif /* IMU_SERVICE_H */
