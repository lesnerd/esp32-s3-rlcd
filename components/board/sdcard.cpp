#include "sdcard.h"

#include <driver/sdmmc_host.h>
#include <esp_log.h>
#include <esp_vfs_fat.h>
#include <sdmmc_cmd.h>

#include "board_pins.h"

static sdmmc_card_t *s_card;

bool sdcard_mount(void)
{
    if (s_card) {
        return true;
    }
    esp_vfs_fat_sdmmc_mount_config_t mount = {};
    mount.format_if_mount_failed = false;
    mount.max_files = 4;
    mount.allocation_unit_size = 16 * 1024;

    sdmmc_host_t host = SDMMC_HOST_DEFAULT();
    sdmmc_slot_config_t slot = SDMMC_SLOT_CONFIG_DEFAULT();
    slot.width = 1;
    slot.clk = BOARD_SD_CLK;
    slot.cmd = BOARD_SD_CMD;
    slot.d0 = BOARD_SD_D0;
    slot.flags |= SDMMC_SLOT_FLAG_INTERNAL_PULLUP;

    if (esp_vfs_fat_sdmmc_mount("/sdcard", &host, &slot, &mount, &s_card) != ESP_OK) {
        s_card = nullptr;
        ESP_LOGI("sdcard", "no card");
        return false;
    }
    return true;
}

uint32_t sdcard_size_mb(void)
{
    if (!s_card) {
        return 0;
    }
    return (uint32_t)((uint64_t)s_card->csd.capacity * s_card->csd.sector_size / (1024 * 1024));
}
