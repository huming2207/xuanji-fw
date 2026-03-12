#include <sys/stat.h>
#include <esp_vfs_fat.h>

#include "mjson.h"
#include "diskman.hpp"

esp_err_t diskman::init()
{
    esp_err_t ret = spi_bus_initialize(SPI2_HOST, &bus_cfg, SPI_DMA_CH_AUTO);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "SPI bus init failed: 0x%x", ret);
        return ret;
    }

    ret = esp_vfs_fat_sdspi_mount(MOUNT_POINT, &sdspi_host, &sdspi_dev_cfg, &mount_cfg, &card);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "FAT disk mount failed: 0x%x", ret);
        return ret;
    }

    ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_LOGW(TAG, "NVS init: formatting...");
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }

    ret = ret ?: nvs_open(NVS_NAMESPACE, NVS_READWRITE, &nvs_handle);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "NVS init failed!");
    }


    return ESP_OK;
}

esp_err_t diskman::load_config()
{
    struct stat cfg_json_st = {};
    if (stat(CONFIG_JSON, &cfg_json_st) < 0) {
        ESP_LOGE(TAG, "load_cfg: Config file not exist? Format & create one now");
        auto ret = esp_vfs_fat_sdcard_format(MOUNT_POINT, card);
        if (ret != ESP_OK) {
            ESP_LOGE(TAG, "load_cfg: Format failed: 0x%x", ret);
            return ret;
        }

        FILE *fp = fopen(CONFIG_JSON, "w");
        if (fp == nullptr) {
            ESP_LOGE(TAG, "load_cfg: can't create config file");
            return ret;
        }

        if (auto written = fwrite(DEFAULT_CONFIG, sizeof(char), sizeof(DEFAULT_CONFIG), fp); written < sizeof(DEFAULT_CONFIG)) {
            ESP_LOGW(TAG, "load_cfg: probably failed to write the default config, len=%ld", written);
            return ret;
        }

        fclose(fp);
    }

    esp_err_t ret = nvs_get_u32(nvs_handle, NVS_KEY_BOOT_CNT, &boot_ctr);
    if (ret == ESP_ERR_NVS_NOT_FOUND) {
        ret = nvs_set_u32(nvs_handle, NVS_KEY_BOOT_CNT, 0);
    } else if (ret == ESP_OK) {
        ret = nvs_set_u32(nvs_handle, NVS_KEY_BOOT_CNT, boot_ctr + 1);
        ret = ret ?: nvs_commit(nvs_handle);
    } else {
        ESP_LOGE(TAG, "load_cfg: nvs boot counter load failed: 0x%x", ret);
        return ret;
    }

    FILE *fp = fopen(CONFIG_JSON, "r");
    if (fp == nullptr) {
        ESP_LOGE(TAG, "load_cfg: failed to open config for reading");
        return ESP_FAIL;
    }

    fseek(fp, 0, SEEK_END);
    auto sz = ftell(fp);
    fseek(fp, 0, SEEK_SET);

    if (sz <= 0) {
        ESP_LOGE(TAG, "load_cfg: invalid file size %ld", sz);
        fclose(fp);
        return ESP_ERR_INVALID_SIZE;
    }

    char *buf = static_cast<char *>(malloc(sz + 1));
    if (buf == nullptr) {
        ESP_LOGE(TAG, "load_cfg: malloc failed for size %ld", sz + 1);
        fclose(fp);
        return ESP_ERR_NO_MEM;
    }

    if (fread(buf, 1, sz, fp) != static_cast<size_t>(sz)) {
        ESP_LOGE(TAG, "load_cfg: read failed");
        free(buf);
        fclose(fp);
        return ESP_FAIL;
    }
    buf[sz] = '\0';
    fclose(fp);

    mjson_get_string(buf, static_cast<int>(sz), "$.wifi.ssid", dev_config.wifi.ssid, sizeof(dev_config.wifi.ssid));
    mjson_get_string(buf, static_cast<int>(sz), "$.wifi.password", dev_config.wifi.password, sizeof(dev_config.wifi.password));

    double dval;
    if (mjson_get_number(buf, static_cast<int>(sz), "$.log.splitInterval", &dval)) {
        dev_config.log.split_interval = static_cast<size_t>(dval);
    }

    // Parse UART1
    const char *u_ptr;
    int u_len;
    if (mjson_find(buf, static_cast<int>(sz), "$.uart[0]", &u_ptr, &u_len) != MJSON_TOK_INVALID) {
        dev_config.uart1.enable = true;
        if (mjson_get_number(buf, static_cast<int>(sz), "$.uart[0].baud", &dval)) dev_config.uart1.baud = static_cast<int32_t>(dval);
        if (mjson_get_number(buf, static_cast<int>(sz), "$.uart[0].bit", &dval)) dev_config.uart1.word_len = static_cast<uint8_t>(dval);
        if (mjson_get_number(buf, static_cast<int>(sz), "$.uart[0].parity", &dval)) dev_config.uart1.parity = static_cast<uint8_t>(dval);
        if (mjson_get_number(buf, static_cast<int>(sz), "$.uart[0].stop", &dval)) dev_config.uart1.stop_bit = static_cast<int8_t>(dval);
        if (mjson_get_number(buf, static_cast<int>(sz), "$.uart[0].txPin", &dval)) dev_config.uart1.io_tx = static_cast<gpio_num_t>(dval);
        if (mjson_get_number(buf, static_cast<int>(sz), "$.uart[0].rxPin", &dval)) dev_config.uart1.io_rx = static_cast<gpio_num_t>(dval);
        if (mjson_get_number(buf, static_cast<int>(sz), "$.uart[0].bootPin", &dval)) dev_config.uart1.io_boot = static_cast<gpio_num_t>(dval);
        if (mjson_get_number(buf, static_cast<int>(sz), "$.uart[0].rstPin", &dval)) dev_config.uart1.io_reset = static_cast<gpio_num_t>(dval);
        if (mjson_get_number(buf, static_cast<int>(sz), "$.uart[0].wakePulse", &dval)) dev_config.uart1.wake_thresh = static_cast<int8_t>(dval);
    }

    // Parse UART2
    if (mjson_find(buf, static_cast<int>(sz), "$.uart[1]", &u_ptr, &u_len) != MJSON_TOK_INVALID) {
        dev_config.uart2.enable = true;
        if (mjson_get_number(buf, static_cast<int>(sz), "$.uart[1].baud", &dval)) dev_config.uart2.baud = static_cast<int32_t>(dval);
        if (mjson_get_number(buf, static_cast<int>(sz), "$.uart[1].bit", &dval)) dev_config.uart2.word_len = static_cast<uint8_t>(dval);
        if (mjson_get_number(buf, static_cast<int>(sz), "$.uart[1].parity", &dval)) dev_config.uart2.parity = static_cast<uint8_t>(dval);
        if (mjson_get_number(buf, static_cast<int>(sz), "$.uart[1].stop", &dval)) dev_config.uart2.stop_bit = static_cast<int8_t>(dval);
        if (mjson_get_number(buf, static_cast<int>(sz), "$.uart[1].txPin", &dval)) dev_config.uart2.io_tx = static_cast<gpio_num_t>(dval);
        if (mjson_get_number(buf, static_cast<int>(sz), "$.uart[1].rxPin", &dval)) dev_config.uart2.io_rx = static_cast<gpio_num_t>(dval);
        if (mjson_get_number(buf, static_cast<int>(sz), "$.uart[1].bootPin", &dval)) dev_config.uart2.io_boot = static_cast<gpio_num_t>(dval);
        if (mjson_get_number(buf, static_cast<int>(sz), "$.uart[1].rstPin", &dval)) dev_config.uart2.io_reset = static_cast<gpio_num_t>(dval);
        if (mjson_get_number(buf, static_cast<int>(sz), "$.uart[1].wakePulse", &dval)) dev_config.uart2.wake_thresh = static_cast<int8_t>(dval);
    }

    free(buf);
    return ESP_OK;
}

diskman::xuanji_config* diskman::config()
{
    return &dev_config;
}
