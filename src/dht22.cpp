#include "dht22.h"
#include <Arduino.h>
#include <driver/gpio.h>
#include <driver/rmt_rx.h>

static constexpr gpio_num_t dataPin = GPIO_NUM_21;
static rmt_channel_handle_t receiver;
static rmt_symbol_word_t pulses[64];
static QueueHandle_t completed;

static bool IRAM_ATTR received(rmt_channel_handle_t, const rmt_rx_done_event_data_t *event, void *) {
    BaseType_t wake = pdFALSE;
    xQueueSendFromISR(completed, &event->num_symbols, &wake);
    return wake == pdTRUE;
}

bool beginDht() {
    completed = xQueueCreate(1, sizeof(size_t));
    rmt_rx_channel_config_t config{};
    config.gpio_num = dataPin;
    config.clk_src = RMT_CLK_SRC_DEFAULT;
    config.resolution_hz = 1000000;
    config.mem_block_symbols = 64;
    rmt_rx_event_callbacks_t callbacks{};
    callbacks.on_recv_done = received;
    if (!completed || rmt_new_rx_channel(&config, &receiver) != ESP_OK ||
        rmt_rx_register_event_callbacks(receiver, &callbacks, nullptr) != ESP_OK ||
        rmt_enable(receiver) != ESP_OK) return false;
    gpio_set_level(dataPin, 1);
    gpio_set_pull_mode(dataPin, GPIO_PULLUP_ONLY);
    return gpio_set_direction(dataPin, GPIO_MODE_INPUT_OUTPUT_OD) == ESP_OK;
}

bool readDht(float &temperature, float &humidity) {
    gpio_set_level(dataPin, 0);
    delayMicroseconds(1200);
    rmt_receive_config_t timing{};
    timing.signal_range_min_ns = 2000;
    timing.signal_range_max_ns = 2000000;
    xQueueReset(completed);
    esp_err_t started = rmt_receive(receiver, pulses, sizeof(pulses), &timing);
    gpio_set_level(dataPin, 1);
    size_t count = 0;
    if (started != ESP_OK || !xQueueReceive(completed, &count, pdMS_TO_TICKS(20))) return false;
    uint8_t bytes[5]{};
    unsigned bits = 0, lastLow = 0;
    bool synced = false;
    for (size_t index = 0; index < count * 2 && bits < 40; ++index) {
        const auto &pulse = pulses[index / 2];
        unsigned width = index % 2 ? pulse.duration1 : pulse.duration0;
        bool high = index % 2 ? pulse.level1 : pulse.level0;
        if (!high) { lastLow = width; continue; }
        if (!synced) { synced = lastLow >= 60 && lastLow <= 105 && width >= 60 && width <= 105; continue; }
        if (lastLow < 30 || lastLow > 75 || width < 15 || width > 100) return false;
        bytes[bits / 8] = (bytes[bits / 8] << 1) | (width > 48);
        ++bits;
    }
    if (bits != 40 || uint8_t(bytes[0]+bytes[1]+bytes[2]+bytes[3]) != bytes[4]) return false;
    humidity = ((bytes[0] << 8) | bytes[1]) / 10.0f;
    temperature = (((bytes[2] & 127) << 8) | bytes[3]) * ((bytes[2] & 128) ? -0.1f : 0.1f);
    return humidity <= 100 && temperature >= -40 && temperature <= 80;
}