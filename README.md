# esp32-s3-rlcd

Stock and crypto dashboard firmware for the Waveshare [ESP32-S3-RLCD-4.2](https://www.waveshare.com/esp32-s3-rlcd-4.2.htm) (ESP-IDF 5.5 + LVGL 9).

- Slim status bar: date and time, temperature, humidity, Wi-Fi signal bars, battery level (with a bolt on USB power), and page dots.
- **Stocks** page: up to 20 Yahoo Finance symbols (2 columns of 10, or one larger column for 10 or fewer).
- **Crypto** page: up to 10 CoinGecko coins with 24h change and a 7-day sparkline.
- **System** page: large temperature and humidity, battery voltage, Wi-Fi, IP, settings URL, clock/RTC state, SD card, uptime, memory, and last sync times.
- Everything is configured from a web page served by the device.

## This board

| | |
|---|---|
| Module | ESP32-S3-WROOM-1-N16R8 (16 MB flash, 8 MB octal PSRAM) |
| Display | 4.2-inch 400x300 reflective LCD, ST7305, 1 bit per pixel |
| Sensors | SHTC3 temperature/humidity (I2C 0x70), PCF85063 RTC (I2C 0x51) |
| Battery | 18650 holder, voltage on ADC1 channel 3 (GPIO4) through a 1/3 divider |
| Buttons | BOOT (GPIO0), KEY (GPIO18) |
| Other | microSD (1-bit SDMMC: CLK 38, CMD 21, D0 39), ES8311/ES7210 audio, USB-C |
| Serial | `/dev/cu.usbmodem2101`, MAC `28:84:85:58:f1:84` |

## Build and flash

```sh
# one-time toolchain setup
brew install cmake ninja
git clone -b v5.5.1 --recursive https://github.com/espressif/esp-idf.git ~/esp/esp-idf
~/esp/esp-idf/install.sh esp32s3

# every shell
. ~/esp/esp-idf/export.sh
idf.py build flash monitor -p /dev/cu.usbmodem2101
```

LVGL and mDNS are fetched by the component manager on the first build.

## First-time setup

1. On first boot (or whenever no Wi-Fi is saved) the board starts an open hotspot named **RLCD-Setup**. The status bar shows `AP` instead of signal bars.
2. Join it from a phone or laptop. A captive portal should open; if not, browse to `http://192.168.4.1`.
3. Enter your Wi-Fi network and press **Save**. The board connects, syncs the clock over NTP (and stores it in the RTC), and starts fetching prices.
4. Afterwards, the settings page is at `http://rlcd.local` (or the IP shown on the System page).

If the saved network can't be reached for 20 seconds, the setup hotspot comes back automatically while the board keeps retrying.

## Settings page

| Setting | Notes |
|---|---|
| Wi-Fi | Network name (with a Scan button) and password. Leave the password empty to keep the saved one. |
| Stocks | Up to 20 Yahoo symbols, e.g. `AAPL, BRK-B, ^GSPC, EURUSD=X`. Refresh interval 30 to 3600 s (default 60). |
| Crypto | Up to 10 CoinGecko ids, e.g. `bitcoin, ethereum, solana, avalanche-2`. Currency (default `usd`). Refresh 60 to 3600 s (default 120). |
| Pages | Enable, disable and reorder pages. |
| Auto-rotate | Switch pages every N seconds (0 = off). |
| Timezone | Common zones or any POSIX TZ string. |
| Units | 12/24-hour clock, Celsius/Fahrenheit. |

The page also shows live status and the latest prices. JSON endpoints: `GET/POST /api/config`, `GET /api/status`, `GET /api/scan`, `POST /api/refresh`.

## Buttons

| Button | Action |
|---|---|
| KEY click | Next page |
| BOOT click | Previous page |
| KEY hold (0.8 s) | Refresh all data now |
| BOOT hold (5 s) | Forget Wi-Fi and restart into setup mode |

## Data sources

- **Stocks**: Yahoo Finance's unofficial API, no key needed. All symbols are requested in one batched call (`/v8/finance/spark`); any symbol missing from that response is retried individually through `/v8/finance/chart`, 1.5 s apart. Yahoo rate-limits aggressively (HTTP 429) and can change these endpoints without notice. On a 429 the round stops immediately, and retries back off from 30 s up to 15 minutes. Symbols that fail keep their last price and are marked with `*`; the footer shows "Fetch failed" when a whole round fails.
- **Crypto**: CoinGecko's public `/coins/markets` API, one batched request per refresh.

## Project layout

```
main/main.cpp                 boot order
components/board/             hardware drivers: ST7305 panel, I2C, SHTC3, PCF85063, battery ADC, buttons, SD card
components/services/          AppState, config store (NVS), Wi-Fi + captive DNS + mDNS, SNTP/RTC,
                              sensor task, Yahoo/CoinGecko fetchers, web portal (web/index.html)
components/ui/                LVGL port, theme, status bar, page manager, pages/
```

Background tasks only write to `AppState` (a mutex-protected model with change flags). A 200 ms LVGL timer in `ui.cpp` takes a snapshot, then updates the status bar and the visible page. LVGL renders RGB565 in direct mode into a PSRAM buffer; the flush callback thresholds only the dirty area into the panel's 1-bit frame buffer and sends the frame over SPI.

## Adding a page

1. Create `components/ui/pages/my_page.cpp`:

   ```cpp
   #include "page.h"
   #include "theme.h"

   namespace {
   lv_obj_t *s_label;
   void create(lv_obj_t *parent) { s_label = ui_label(parent, &lv_font_montserrat_28); lv_obj_center(s_label); }
   void update(const AppState &st, const AppConfig &cfg, uint32_t changes) { /* refresh widgets */ }
   }  // namespace

   extern const Page kMyPage = {"mypage", "My page", create, update};
   ```

2. Add it to `SRCS` in `components/ui/CMakeLists.txt`.
3. Add `extern const Page kMyPage;` and `&kMyPage` to `components/ui/pages_registry.cpp`.

The page then appears in the settings page, where it can be enabled and ordered. If it needs new data, add fields to `AppState` and a `CH_*` flag, and fill them from a service task.

## References

- Official examples and factory firmware: [waveshareteam/ESP32-S3-RLCD-4.2](https://github.com/waveshareteam/ESP32-S3-RLCD-4.2)
- XiaoZhi voice firmware (target `waveshare-esp32-s3-rlcd-4.2`): [78/xiaozhi-esp32](https://github.com/78/xiaozhi-esp32)
- ESPHome device notes: [Waveshare ESP32-S3-RLCD-4.2](https://devices.esphome.io/devices/waveshare-esp32-s3-rlcd-42/)
