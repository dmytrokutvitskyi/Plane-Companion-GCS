#include "FreeRTOS.h"
#include "board.h"
#include "frame.h"
#include "queue.h"
#include "semphr.h"
#include "spi_imu.h"
#include "task.h"
#include <math.h>
#include <stdint.h>

typedef struct {
    float roll;
    float pitch;
    float yaw;
    uint32_t seq;
    uint32_t tick;
} imu_msg_t;

static SemaphoreHandle_t g_sample_sem;
static SemaphoreHandle_t g_state_mutex;
static QueueHandle_t g_imu_queue;
static volatile uint32_t g_timer_ticks;
static volatile int g_failsafe;
static float g_yaw;

void Timer0_Handler(void) {
    BaseType_t woken = pdFALSE;
    volatile uint32_t* timer_int = (volatile uint32_t*)0x4000000Cu;
    *timer_int = 1u;
    g_timer_ticks += 1u;
    xSemaphoreGiveFromISR(g_sample_sem, &woken);
    portYIELD_FROM_ISR(woken);
}

void vApplicationMallocFailedHook(void) {
    for (;;) {
    }
}

void vApplicationStackOverflowHook(TaskHandle_t task, char* name) {
    (void)task;
    (void)name;
    for (;;) {
    }
}

static int16_t spi_read_be16(uint8_t reg) {
    uint8_t hi = 0;
    uint8_t lo = 0;
    spi_imu_cs(1);
    (void)spi_imu_transfer((uint8_t)(reg | 0x80u));
    hi = spi_imu_transfer(0);
    lo = spi_imu_transfer(0);
    spi_imu_cs(0);
    return (int16_t)(((uint16_t)hi << 8) | lo);
}

static void sensor_task(void* arg) {
    imu_msg_t msg;
    (void)arg;
    for (;;) {
        if (xSemaphoreTake(g_sample_sem, portMAX_DELAY) != pdTRUE) {
            continue;
        }
        if (g_timer_ticks < 3u) {
            continue;
        }
        spi_imu_set_sample(0, 0, 2048, 0);
        msg.roll =
            atan2f((float)spi_read_be16(0x21) / 2048.0f, (float)spi_read_be16(0x23) / 2048.0f) *
            57.2957795f;
        msg.pitch = atan2f(-(float)spi_read_be16(0x1F) / 2048.0f, 1.0f) * 57.2957795f;
        xSemaphoreTake(g_state_mutex, portMAX_DELAY);
        g_yaw += ((float)spi_read_be16(0x29) / 16.4f) * 0.02f;
        msg.yaw = g_yaw;
        xSemaphoreGive(g_state_mutex);
        msg.seq = g_timer_ticks;
        msg.tick = g_timer_ticks * 20u;
        (void)xQueueSend(g_imu_queue, &msg, 0);
    }
}

static void link_task(void* arg) {
    imu_msg_t msg;
    uint8_t frame[30];
    (void)arg;
    for (;;) {
        if (xQueueReceive(g_imu_queue, &msg, pdMS_TO_TICKS(100)) == pdTRUE) {
            frame_encode(msg.seq, msg.tick, msg.roll, msg.pitch, msg.yaw, 110.0f, frame);
            uart_write(frame, 30u);
            g_failsafe = 0;
        } else {
            g_failsafe = 1;
        }
    }
}

static void supervisor_task(void* arg) {
    (void)arg;
    for (;;) {
        led_set(g_failsafe ? 0x2u : 0x1u);
        vTaskDelay(pdMS_TO_TICKS(50));
    }
}

int main(void) {
    board_init();
    spi_imu_init();
    if (spi_imu_read_whoami() != 0x47) {
        led_set(0x2u);
        for (;;) {
        }
    }
    spi_imu_cs(1);
    (void)spi_imu_transfer(0x4E);
    spi_imu_write_data(0x0F);
    spi_imu_cs(0);

    g_sample_sem = xSemaphoreCreateBinary();
    g_state_mutex = xSemaphoreCreateMutex();
    g_imu_queue = xQueueCreate(4, sizeof(imu_msg_t));
    if (g_sample_sem == 0 || g_state_mutex == 0 || g_imu_queue == 0) {
        for (;;) {
        }
    }
    timer0_start_50hz();
    xTaskCreate(sensor_task, "sensor", 256, 0, 3, 0);
    xTaskCreate(link_task, "link", 256, 0, 2, 0);
    xTaskCreate(supervisor_task, "guard", 128, 0, 1, 0);
    vTaskStartScheduler();
    for (;;) {
    }
}
