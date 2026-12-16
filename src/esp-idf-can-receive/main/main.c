#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <inttypes.h>
#include "driver/gpio.h"
#include "esp_err.h"
#include "esp_log.h"
#include "esp_twai.h"
#include "esp_twai_onchip.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

#define TAG "CAN_RX"
#define CAN_TX_GPIO GPIO_NUM_19
#define CAN_RX_GPIO GPIO_NUM_20
#define CAN_BITRATE_HZ 500000

#define LED_GPIO GPIO_NUM_15
#define LED_ON_LEVEL 0   // Active-low sur XIAO ESP32-C6
#define LED_OFF_LEVEL 1
#define LED_PULSE_MS 100

#define RX_QUEUE_LEN 16
#define CAN_MAX_DATA_BYTES 8

typedef struct {
    uint32_t id;
    uint8_t ide;
    uint8_t rtr;
    uint32_t dlc;
    uint8_t data[CAN_MAX_DATA_BYTES];
    size_t len;
} can_rx_msg_t;

static bool IRAM_ATTR twai_rx_done_cb(twai_node_handle_t handle,
                                      const twai_rx_done_event_data_t *edata,
                                      void *user_ctx)
{
    (void)edata;
    QueueHandle_t rx_queue = (QueueHandle_t)user_ctx;
    BaseType_t high_task_woken = pdFALSE;

    uint8_t raw_buf[CAN_MAX_DATA_BYTES] = {0};
    twai_frame_t rx_frame = {
        .buffer = raw_buf,
        .buffer_len = sizeof(raw_buf),
    };

    if (twai_node_receive_from_isr(handle, &rx_frame) == ESP_OK) {
        size_t copy_len = (rx_frame.buffer_len <= CAN_MAX_DATA_BYTES) ? rx_frame.buffer_len : CAN_MAX_DATA_BYTES;
        can_rx_msg_t msg = {
            .id = rx_frame.header.id,
            .ide = rx_frame.header.ide,
            .rtr = rx_frame.header.rtr,
            .dlc = rx_frame.header.dlc,
            .len = copy_len,
        };
        if (copy_len > 0) {
            memcpy(msg.data, raw_buf, copy_len);
        }
        xQueueSendFromISR(rx_queue, &msg, &high_task_woken);
    }

    return (high_task_woken == pdTRUE);
}

void app_main(void)
{
    gpio_reset_pin(LED_GPIO);
    gpio_set_direction(LED_GPIO, GPIO_MODE_OUTPUT);
    gpio_set_level(LED_GPIO, LED_OFF_LEVEL);

    QueueHandle_t rx_queue = xQueueCreate(RX_QUEUE_LEN, sizeof(can_rx_msg_t));
    configASSERT(rx_queue != NULL);

    twai_onchip_node_config_t node_config = {
        .io_cfg = {
            .tx = CAN_TX_GPIO,
            .rx = CAN_RX_GPIO,
            .quanta_clk_out = GPIO_NUM_NC,
            .bus_off_indicator = GPIO_NUM_NC,
        },
        .bit_timing = {
            .bitrate = CAN_BITRATE_HZ,
            .sp_permill = 750,
        },
        .tx_queue_depth = 4,
        .flags = {
            .enable_self_test = 0,
            .enable_listen_only = 0, // Doit rester à 0 pour acquitter (ACK) les trames reçues
        },
    };

    twai_node_handle_t twai_node = NULL;
    ESP_ERROR_CHECK(twai_new_node_onchip(&node_config, &twai_node));

    twai_event_callbacks_t cbs = {
        .on_rx_done = twai_rx_done_cb,
    };
    ESP_ERROR_CHECK(twai_node_register_event_callbacks(twai_node, &cbs, rx_queue));
    ESP_ERROR_CHECK(twai_node_enable(twai_node));

    ESP_LOGI(TAG, "Récepteur CAN actif (TX=GPIO19, RX=GPIO20, %d bit/s)", CAN_BITRATE_HZ);

    can_rx_msg_t msg;
    while (1) {
        if (xQueueReceive(rx_queue, &msg, portMAX_DELAY) == pdTRUE) {
            gpio_set_level(LED_GPIO, LED_ON_LEVEL);

            char hex_str[CAN_MAX_DATA_BYTES * 3 + 1] = {0};
            size_t pos = 0;
            for (size_t i = 0; i < msg.len && pos + 3 < sizeof(hex_str); i++) {
                pos += (size_t)snprintf(&hex_str[pos], sizeof(hex_str) - pos, "%02X ", msg.data[i]);
            }

            ESP_LOGI(TAG, "Trame reçue | ID=0x%03" PRIX32 " (%s) DLC=%" PRIu32 " | Données: %s",
                     msg.id,
                     msg.ide ? "EXT" : "STD",
                     msg.dlc,
                     hex_str);

            vTaskDelay(pdMS_TO_TICKS(LED_PULSE_MS));
            gpio_set_level(LED_GPIO, LED_OFF_LEVEL);
        }
    }
}