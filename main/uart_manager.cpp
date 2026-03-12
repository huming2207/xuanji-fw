#include <esp_log.h>
#include <cstring>
#include "uart_manager.hpp"


void uart_manager::task_handler(void *param)
{
    auto *ctx = static_cast<uart_manager *>(param);

    // UART Rx task: To Gemini or Qwen: fill your UART task loop here later
    while (true) {
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

esp_err_t uart_manager::init(diskman::xuanji_config *cfg, uart_port_t _port, const char* name)
{
    if (cfg == nullptr || name == nullptr) return ESP_ERR_INVALID_ARG;

    // Determine which UART to use from the provided name
    diskman::xuanji_config_uart *target_cfg = &cfg->uart1;
    port = _port;

    if (!target_cfg->enable) {
        ESP_LOGW(TAG, "init: UART %s is disabled in config, skipping", name);
        uart_driver_delete(port);
        return ESP_OK;
    }

    // Create FreeRTOS ringbuffer with size 32KB
    rx_ringbuf = xRingbufferCreate(32768, RINGBUF_TYPE_NOSPLIT);
    if (rx_ringbuf == nullptr) {
        ESP_LOGE(TAG, "init: failed to create ringbuffer");
        return ESP_ERR_NO_MEM;
    }

    // 1. Create FreeRTOS task with name from parameter, stack size 8KB
    auto task_ret = xTaskCreate(task_handler, name, 8192, this, 10, &uart_task);
    if (task_ret != pdPASS) {
        ESP_LOGE(TAG, "init: failed to create task");
        return ESP_ERR_NO_MEM;
    }

    // Initialise UART based on the given diskman::xuanji_config
    uart_cfg.baud_rate = target_cfg->baud;
    uart_cfg.data_bits = static_cast<uart_word_length_t>(target_cfg->word_len - 5);
    
    // Parity mapping: 0=disable, 1=odd, 2=even?
    if (target_cfg->parity == 1) uart_cfg.parity = UART_PARITY_ODD;
    else if (target_cfg->parity == 2) uart_cfg.parity = UART_PARITY_EVEN;
    else uart_cfg.parity = UART_PARITY_DISABLE;

    // Stop bits mapping: 1=1bit, 2=2bit?
    if (target_cfg->stop_bit == 2) uart_cfg.stop_bits = UART_STOP_BITS_2;
    else uart_cfg.stop_bits = UART_STOP_BITS_1;

    uart_cfg.flow_ctrl = UART_HW_FLOWCTRL_DISABLE;
    uart_cfg.rx_flow_ctrl_thresh = 0;
    uart_cfg.source_clk = UART_SCLK_DEFAULT;

    esp_err_t ret = uart_driver_install(port, 3072, 0, 8, &uart_events, 0);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "init: driver install failed: 0x%x", ret);
        return ret;
    }

    ret = uart_param_config(port, &uart_cfg);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "init: param config failed: 0x%x", ret);
        return ret;
    }

    ret = uart_set_pin(port, target_cfg->io_tx, target_cfg->io_rx, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "init: set pin failed: 0x%x", ret);
        return ret;
    }

    // Set the UART pattern detection to detect LF character ('\n')
    ret = uart_enable_pattern_det_baud_intr(port, '\n', 1, 9, 0, 0);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "init: pattern det setup failed: 0x%x", ret);
        return ret;
    }

    return ESP_OK;
}
