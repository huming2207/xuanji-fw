#pragma once

#include <driver/uart.h>
#include <freertos/FreeRTOS.h>
#include <freertos/ringbuf.h>
#include <freertos/task.h>
#include <freertos/queue.h>

#include <esp_err.h>

#include "diskman.hpp"


class uart_manager
{
public:
    esp_err_t init(diskman::xuanji_config *cfg, uart_port_t _port, const char *name = "uart1");

private:
    static void task_handler(void *param);

private:
    RingbufHandle_t rx_ringbuf = nullptr;
    TaskHandle_t uart_task = nullptr;
    QueueHandle_t uart_events = nullptr;
    uart_port_t port = UART_NUM_MAX;
    uart_config_t uart_cfg = {};

    static constexpr char TAG[] = "uart_man";
};

