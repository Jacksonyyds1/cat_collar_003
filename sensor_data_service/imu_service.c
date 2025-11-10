
#include "imu_service.h"
#include "lsm6dsv.h"
// #include "sl_sleeptimer.h"
#include "FreeRTOS.h"
#include "task.h"
#include "cmsis_os2.h" // FreeRTOS V2 API

#include "common.h"
#include <inttypes.h> // For PRId64

// 其他传感器驱动
#include <math.h>
#include "bmm350.h"
#include "mlx90632.h"
#include "spa06_003.h"

static imu_output_cb_t callback; // callback for sampled data
static int trig_cnt;
struct bmm350_mag_temp_data mag_data;

// static imu_operation_mode_t imu_operation_mode = IMU_INTERRUPT_MODE;
static int imu_sampling(void);

TaskHandle_t imu_task_handle = NULL;
volatile bool imu_task_running = false;
uint32_t imu_sample_period_ms = 0;

// 外部传感器设备句柄（在bmm350.c中定义）
extern struct bmm350_dev dev;  // BMM350全局设备句柄
static bool sensors_initialized = false;
static bool mlx90632_initialized = false;  // MLX90632初始化标志

// MLX90632温度缓存（降低采样频率）
#define MLX90632_SAMPLE_INTERVAL 60  // 每60个采样读取一次温度（60Hz下为1秒）
static int16_t cached_temp_object = 0;
static int16_t cached_temp_ambient = 0;

static int imu_sampling(void)
{
	imu_sample_t sample = {0};

	int16_t accelerometer[3]; // 单位：mg
  	int32_t gyroscope[3];     // 单位：mdps
	sample.timestamp =  get_unix_timestamp();
	sample.sample_count = trig_cnt;

    // 读取LSM6DSV IMU数据
    lsm6dsv_readdata(accelerometer, gyroscope);
    sample.ax = accelerometer[0];
    sample.ay = accelerometer[1];
    sample.az = accelerometer[2];
    sample.gx = gyroscope[0];
    sample.gy = gyroscope[1];
    sample.gz = gyroscope[2];



	sample.mx = (int16_t)((mag_data.x)*10);
	sample.my = (int16_t)((mag_data.y)*10);
	sample.mz = (int16_t)((mag_data.z)*10);

	// 读取MLX90632温度数据（降低采样频率，避免阻塞）
	// 温度变化缓慢，不需要60Hz采样，每隔MLX90632_SAMPLE_INTERVAL个采样读取一次
	if (sensors_initialized && mlx90632_initialized && (trig_cnt % MLX90632_SAMPLE_INTERVAL == 0)) {
		double ambient_temp = 0.0;
		double object_temp = 0.0;
		if (mlx90632_measurment_cb(&ambient_temp, &object_temp) == SL_STATUS_OK) {
			// MLX90632返回°C，需要转换为0.01°C单位
			cached_temp_object = (int16_t)((object_temp * 100));
			cached_temp_ambient = (int16_t)((ambient_temp * 100));
		}
		// 读取失败不清空缓存，继续使用上一次的值
	}

	// 使用缓存的温度值（所有采样都使用最近一次读取的温度）
	sample.temp_object = cached_temp_object;
	sample.temp_ambient = cached_temp_ambient;

	// 读取SPA06气压数据（仅气压，不需要温度）
	// spa06_get_pressure() 返回单位: 0.1Pa
	sample.pressure = spa06_get_pressure();

	// 预留字段
	sample.reserved = 0;

	if (callback != NULL) {
		callback(sample);
	}

	trig_cnt++;
	// app_log_debug("sample count: %d\r\n", trig_cnt);
	// uint32_t timestamp_high = (uint32_t)(sample.timestamp >> 32);
	// uint32_t timestamp_low = (uint32_t)(sample.timestamp & 0xFFFFFFFF);
	// app_log_debug("timestamp high: %u, low: %u\r\n", timestamp_high, timestamp_low);
	// app_log_debug("timestamp: %llu\r\n", sample.timestamp);
	// app_log_debug("timestamp: %u%012u\r\n",
    //           (uint32_t)(sample.timestamp / 1000000000),
    //           (uint32_t)(sample.timestamp % 1000000000));
	// printf ("value = %" PRId64 "\n", sample.timestamp);//"I64d"
	// app_log_debug("timestamp: %ld\r\n", sample.timestamp);
	// app_log_debug("ax: %d, ay: %d, az: %d, gx: %d, gy: %d, gz: %d\r\n", sample.ax, sample.ay, sample.az, sample.gx, sample.gy, sample.gz);
	return 0;
}

static void imu_sampling_task(void *argument)
{
	UNUSED_PARAMETER(argument);
    TickType_t xLastWakeTime = xTaskGetTickCount();
 
	bmm350_set_powermode(BMM350_NORMAL_MODE, &dev);
    while (imu_task_running) {
		bmm350_get_compensated_mag_xyz_temp_data(&mag_data, &dev);
        imu_sampling();
        
        vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(imu_sample_period_ms));
    }
    
    // 任务退出前清理
	app_log_debug("delete IMU sampling task!\r\n");
    trig_cnt = 0;
    callback = NULL;
    imu_task_handle = NULL;
    vTaskDelete(NULL);
}


int imu_enable(output_data_rate_t rate, imu_output_cb_t cb)
{

	if (rate == IMU_ODR_0_HZ) {
		if (imu_task_handle != NULL){
			imu_task_running = false;

			// 等待任务安全退出（增加等待时间，确保任务完全退出）
			// 需要足够的时间让任务完成当前flash写入操作
			uint32_t wait_time = imu_sample_period_ms * 5;  // 增加到5个采样周期
			if (wait_time < 100) wait_time = 100;  // 最少等待100ms

			// 多次检查任务是否已退出
			for (int retry = 0; retry < 10 && imu_task_handle != NULL; retry++) {
				osDelay(pdMS_TO_TICKS(wait_time / 10));
			}

			// 如果任务还未退出，记录错误但不强制删除
			// 强制删除可能导致资源泄漏和系统死锁
			if (imu_task_handle != NULL) {
				app_log_error("IMU task failed to exit gracefully after %dms - possible deadlock!\r\n", wait_time);
				// 不要强制删除任务，让它自然退出
				// 强制删除会导致文件句柄损坏、互斥锁未释放等问题
			}
		}
		callback = NULL;
	}else {
		// 如果任务已在运行，先停止
		if (imu_task_handle != NULL) {
			imu_task_running = false;
			osDelay(pdMS_TO_TICKS(10));
		}
		
		callback = cb;
		imu_sample_period_ms = 1000 / rate;
		trig_cnt = 0; // clear count when enabling with a non-zero rate
	
		imu_task_running = true;
		BaseType_t status = xTaskCreate(
			imu_sampling_task,
			"IMUSampling",
			configMINIMAL_STACK_SIZE + 256,  // 适当增加栈大小
			NULL,
			osPriorityNormal2,            // 中等优先级
			&imu_task_handle
		);
		
		if (status != pdPASS) {
			app_log_error("Failed to create IMU sampling task!");
			imu_task_running = false;
			return -1;
		}
	}
    
    return 0;
}

int imu_get_trigger_count(void)
{
	return trig_cnt;
}

// 初始化其他传感器（BMM350, SPA06, MLX90632等）
void imu_sensors_init(void)
{
	// BMM350磁力计已经在其他地方初始化，这里只设置标志
	// SPA06气压传感器已经在其他地方初始化

	// 尝试初始化MLX90632温度传感器
	if (mlx90632_init() == SL_STATUS_OK) {
		mlx90632_initialized = true;
		app_log_info("MLX90632 temperature sensor initialized\r\n");
	} else {
		mlx90632_initialized = false;
		app_log_warning("MLX90632 initialization failed, will retry during sampling\r\n");
	}

	sensors_initialized = true;
	app_log_info("Multi-sensor sampling enabled\r\n");
}

