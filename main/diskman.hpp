#pragma once

#include <driver/sdspi_host.h>
#include <sd_protocol_types.h>
#include <esp_err.h>
#include <nvs_flash.h>

class diskman
{
public:
    static diskman &instance()
    {
        static diskman _instance;
        return _instance;
    }

    void operator=(diskman const &) = delete;
    diskman(diskman const &) = delete;

    struct xuanji_config_uart
    {
        bool enable;
        uint8_t word_len; // UART word (bits per frame)
        uint8_t parity; // 0 means
        int8_t stop_bit; // UART stop bit
        int8_t wake_thresh; //
        int32_t baud; // UART baud rate
        gpio_num_t io_tx; // Tx pin, optional, negative to ignore
        gpio_num_t io_rx; // Rx pin, must not be negative
        gpio_num_t io_boot; // IO for bootloader entry, optional, negative to ignore
        gpio_num_t io_reset; // IO for resetting the slave, optional, negative to ignore
    };

    struct xuanji_config
    {
        struct
        {
            char ssid[32];
            char password[64];
        } wifi;
        struct
        {
            uint32_t split_interval; // Create a file every split_interval minutes
        } log;
        xuanji_config_uart uart1;
        xuanji_config_uart uart2;
    };

private:
    diskman() = default;

public:
    esp_err_t init();
    esp_err_t load_config();
    xuanji_config *config();

private:
    nvs_handle_t nvs_handle = 0;
    uint32_t boot_ctr = 0;
    sdmmc_card_t *card = nullptr;
    xuanji_config dev_config = {};

    static constexpr char NVS_NAMESPACE[] = "xuanji";
    static constexpr char NVS_KEY_BOOT_CNT[] = "boot_ctr";
    static constexpr char TAG[] = "diskman";
    static constexpr char MOUNT_POINT[] = "/sdcard";
    static constexpr char CONFIG_JSON[] = "/sdcard/log_cfg.json";
    static constexpr char DEFAULT_CONFIG[] = R"({
  "wifi": {
    "ssid": "",
    "password": ""
  },
  "uart": [
    {
      "name": "uart0",
      "baud": 115200,
      "bit": 8,
      "parity": 0,
      "stop": 1,
      "txPin": -1,
      "rxPin": 2,
      "bootPin": -1,
      "rstPin": -1,
      "wakePulse": 3,
    }
  ]
})";
    static constexpr sdspi_device_config_t sdspi_dev_cfg = {
        .host_id = SPI2_HOST,
        .gpio_cs = GPIO_NUM_23,
        .gpio_cd = GPIO_NUM_NC,
        .gpio_wp = GPIO_NUM_NC,
        .gpio_int = GPIO_NUM_NC,
        .gpio_wp_polarity = true,
        .duty_cycle_pos = 0,
    };

    static constexpr esp_vfs_fat_sdmmc_mount_config_t mount_cfg = {
        .format_if_mount_failed = true,
        .max_files = 8,
        .allocation_unit_size = 1024,
        .disk_status_check_enable = true,
        .use_one_fat = false,
    };

    static constexpr spi_bus_config_t bus_cfg = {
        .mosi_io_num = GPIO_NUM_18,
        .miso_io_num = GPIO_NUM_20,
        .sclk_io_num = GPIO_NUM_19,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
    };
    static constexpr sdmmc_host_t sdspi_host = SDSPI_HOST_DEFAULT();
};
