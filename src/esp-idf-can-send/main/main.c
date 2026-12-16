#include <stdio.h>
#include <stdint.h>
#include <inttypes.h>
#include "driver/gpio.h"
#include "esp_err.h"
#include "esp_log.h"
#include "esp_twai.h"
#include "esp_twai_onchip.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"



#define TAG "CAN_TX"
#define CAN_TX_GPIO GPIO_NUM_19
#define CAN_RX_GPIO GPIO_NUM_20
#define CAN_BITRATE_HZ 500000

#define LED_GPIO GPIO_NUM_15
#define LED_ON_LEVEL 0   // Active-low on XIAO ESP32-C6
#define LED_OFF_LEVEL 1
#define LED_PULSE_MS 100
#define TX_INTERVAL_MS 1000

void app_main(void)
{
    gpio_reset_pin(LED_GPIO);
    gpio_set_direction(LED_GPIO, GPIO_MODE_OUTPUT);
    gpio_set_level(LED_GPIO, LED_OFF_LEVEL);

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
        .tx_queue_depth = 8,
        .flags = {
            .enable_self_test = 0, // Set to 1 for isolated testing without another CAN node
        },
    };

    twai_node_handle_t twai_node = NULL;
    ESP_ERROR_CHECK(twai_new_node_onchip(&node_config, &twai_node));
    ESP_ERROR_CHECK(twai_node_enable(twai_node));

    ESP_LOGI(TAG, "CAN Sender ready");

    uint8_t payload[4] = {0x01, 0x02, 0x03, 0x00};
    twai_frame_t tx_frame = {
        .header = {
            .id = 0x123,
            .dlc = sizeof(payload),
            .ide = 0, // 0 = ID standard 11 bits, 1 = ID étendu 29 bits
            .rtr = 0, // 0 = trame de données, 1 = trame distante (RTR)
        },
        .buffer = payload,
        .buffer_len = sizeof(payload),
    };

    uint8_t counter = 0;

    while (1) {
        payload[3] = counter++;
        esp_err_t err = twai_node_transmit(twai_node, &tx_frame, pdMS_TO_TICKS(1000));
        if (err == ESP_OK) {
            gpio_set_level(LED_GPIO, LED_ON_LEVEL);
            ESP_LOGI(TAG, "Frame sent (ID=0x%03" PRIX32 ", counter=0x%02X)",
                     tx_frame.header.id, payload[3]);
            vTaskDelay(pdMS_TO_TICKS(LED_PULSE_MS));
            gpio_set_level(LED_GPIO, LED_OFF_LEVEL);
        } else {
            gpio_set_level(LED_GPIO, LED_OFF_LEVEL);
            ESP_LOGW(TAG, "Frame send failed: %s", esp_err_to_name(err));
        }

        vTaskDelay(pdMS_TO_TICKS(TX_INTERVAL_MS));
    }
}