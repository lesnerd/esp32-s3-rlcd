#pragma once

#define WIFI_SETUP_AP_SSID "RLCD-Setup"
#define WIFI_MDNS_HOSTNAME "rlcd"

void wifi_mgr_start(void);
// Re-reads Wi-Fi credentials from the config store and reconnects.
void wifi_mgr_reconfigure(void);
// Refreshes RSSI in AppState. Called periodically by the sensor task.
void wifi_mgr_poll(void);
bool wifi_mgr_connected(void);
// Scans for nearby networks; returns a malloc'd JSON array of {ssid, rssi, secure}.
char *wifi_mgr_scan_json(void);
