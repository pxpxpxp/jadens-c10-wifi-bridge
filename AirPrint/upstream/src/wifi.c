#include "wifi.h"

#include <stdio.h>
#include <stdatomic.h>
#include "esp_timer.h"
#include <string.h>

#include "esp_check.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "driver/uart.h"
#include "esp_system.h"
#include "freertos/task.h"
#include "nvs.h"
#include "nvs_flash.h"

static const char *TAG = "wifi_sta";

static atomic_bool s_connected;
static esp_timer_handle_t retry_timer;
static int s_retries;
static esp_netif_t *s_netif;

static void retry_connect(void *arg)
{
    if (!atomic_load(&s_connected)) {
        esp_err_t err=esp_wifi_connect();
        if (err!=ESP_OK) {
            ESP_LOGW(TAG,"retry start failed: %s",esp_err_to_name(err));
            esp_timer_start_once(retry_timer,5000000);
        }
    }
}

static void on_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        retry_connect(NULL);
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        const wifi_event_sta_disconnected_t *d = data;
        s_connected = false;
        unsigned delay = 1U << (s_retries < 5 ? s_retries++ : 5);
        ESP_LOGW(TAG, "disconnected (reason %d); retry in %u s", d->reason,delay);
        esp_timer_stop(retry_timer);
        esp_timer_start_once(retry_timer,delay*1000000ULL);
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        const ip_event_got_ip_t *e = data;
        ESP_LOGI(TAG, "connected, IP " IPSTR, IP2STR(&e->ip_info.ip));
        s_retries = 0;
        s_connected = true;
        esp_timer_stop(retry_timer);
    }
}

struct creds { char ssid[33]; char pass[64]; };

static bool valid(const char *s,size_t min,size_t max)
{
    size_t n=strlen(s);
    if (n<min || n>max) return false;
    for (size_t i=0;i<n;i++)
        if ((unsigned char)s[i]<32 || s[i]==127) return false;
    return true;
}

static bool read_creds(struct creds *c)
{
    nvs_handle_t h;
    if (nvs_open("c10_airprint",NVS_READONLY,&h)!=ESP_OK) return false;
    size_t len=sizeof(*c);
    esp_err_t e=nvs_get_blob(h,"wifi",c,&len);
    nvs_close(h);
    return e==ESP_OK && len==sizeof(*c) &&
           c->ssid[32]==0 && c->pass[63]==0 && valid(c->ssid,1,32) && valid(c->pass,8,63);
}

static bool save_creds(const struct creds *c)
{
    nvs_handle_t h;
    if (nvs_open("c10_airprint",NVS_READWRITE,&h)!=ESP_OK) return false;
    esp_err_t e=nvs_set_blob(h,"wifi",c,sizeof(*c));
    if (e==ESP_OK) e=nvs_commit(h);
    nvs_close(h);
    return e==ESP_OK;
}

static void provision(void *arg)
{
    char line[72]={0};
    struct creds c={0};
    size_t at=0;
    bool bad=false;
    for (;;) {
        unsigned char ch;
        if (uart_read_bytes(UART_NUM_0,&ch,1,pdMS_TO_TICKS(250))!=1) continue;
        if (ch=='\r') continue;
        if (ch!='\n') {
            if (at<sizeof(line)-1 && ch>=32 && ch!=127) line[at++]=ch;
            else bad=true;
            continue;
        }
        line[at]=0;
        if (!bad && !strcmp(line,"status")) puts("Freenove FNK0085B / C10 AirPrint 1.0 (airprint)");
        if (!bad && !strncmp(line,"ssid ",5)) {
            memset(&c,0,sizeof(c));
            if (valid(line+5,1,32)) {
                memcpy(c.ssid,line+5,strlen(line+5)+1);
                puts("SSID staged");
            } else puts("Invalid SSID");
        } else if (!bad && !strncmp(line,"pass ",5)) {
            if (!c.ssid[0] || !valid(line+5,8,63)) puts("Expected an SSID and an 8-63 byte WPA2 password");
            else {
                memcpy(c.pass,line+5,strlen(line+5)+1);
                if (save_creds(&c)) {
                    memset(&c,0,sizeof(c));
                    memset(line,0,sizeof(line));
                    puts("Wi-Fi settings saved.");
                    fflush(stdout);
                    vTaskDelay(pdMS_TO_TICKS(300));
                    esp_restart();
                }
                memset(c.pass,0,sizeof(c.pass));
                puts("Could not save Wi-Fi settings");
            }
        }
        memset(line,0,sizeof(line));
        at=0;
        bad=false;
    }
}

esp_err_t wifi_start(const char *hostname)
{
    // Do not erase NVS: the previous bridge may use the same partition.
    ESP_RETURN_ON_ERROR(uart_driver_install(UART_NUM_0, 512, 0, 0, NULL, 0), TAG, "UART");
    if (xTaskCreate(provision, "wifi_setup", 4096, NULL, 4, NULL) != pdPASS)
        return ESP_ERR_NO_MEM;
    ESP_RETURN_ON_ERROR(nvs_flash_init(), TAG, "nvs");
    struct creds c = {0};
    if (!read_creds(&c)) {
        puts("No AirPrint Wi-Fi settings yet. Open the browser flasher to save Wi-Fi.");
        return ESP_ERR_NOT_FOUND;
    }
    ESP_RETURN_ON_ERROR(esp_netif_init(), TAG, "netif");
    ESP_RETURN_ON_ERROR(esp_event_loop_create_default(), TAG, "event loop");
    s_netif = esp_netif_create_default_wifi_sta();
    ESP_RETURN_ON_FALSE(s_netif,ESP_ERR_NO_MEM,TAG,"default Wi-Fi netif");
    ESP_RETURN_ON_ERROR(esp_netif_set_hostname(s_netif, hostname),TAG,"hostname");

    // the driver's own info logs include the SSID; keep warnings only
    esp_log_level_set("wifi", ESP_LOG_WARN);
    esp_log_level_set("wifi_init", ESP_LOG_WARN);
    wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    ESP_RETURN_ON_ERROR(esp_wifi_init(&init), TAG, "wifi init");
    const esp_timer_create_args_t retry={.callback=retry_connect,.name="wifi_retry"};
    ESP_RETURN_ON_ERROR(esp_timer_create(&retry,&retry_timer),TAG,"retry timer");
    ESP_RETURN_ON_ERROR(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, on_event, NULL),TAG,"Wi-Fi events");
    ESP_RETURN_ON_ERROR(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, on_event, NULL),TAG,"IP events");

    wifi_config_t cfg = {0};
    memcpy(cfg.sta.ssid,c.ssid,sizeof(cfg.sta.ssid));
    memcpy(cfg.sta.password,c.pass,sizeof(cfg.sta.password));
    memset(&c,0,sizeof(c));
    cfg.sta.threshold.authmode = WIFI_AUTH_WPA2_PSK;
    cfg.sta.pmf_cfg.capable = true;
    ESP_RETURN_ON_ERROR(esp_wifi_set_mode(WIFI_MODE_STA), TAG, "mode");
    ESP_RETURN_ON_ERROR(esp_wifi_set_storage(WIFI_STORAGE_RAM), TAG, "RAM config");
    ESP_RETURN_ON_ERROR(esp_wifi_set_config(WIFI_IF_STA, &cfg), TAG, "config");
    // no modem sleep: a sleeping station answers mDNS / IPP slowly
    esp_wifi_set_ps(WIFI_PS_NONE);
    ESP_RETURN_ON_ERROR(esp_wifi_start(), TAG, "start");

    ESP_LOGI(TAG, "connecting as %s", hostname);
    return ESP_OK;
}

bool wifi_connected(void)
{
    return s_connected;
}

bool wifi_get_ip(char *buf, size_t n)
{
    esp_netif_ip_info_t ip;
    if (!s_connected || !s_netif || esp_netif_get_ip_info(s_netif, &ip) != ESP_OK) {
        if (n)
            buf[0] = 0;
        return false;
    }
    snprintf(buf, n, IPSTR, IP2STR(&ip.ip));
    return true;
}

int wifi_rssi(void)
{
    int rssi = 0;
    if (!s_connected || esp_wifi_sta_get_rssi(&rssi) != ESP_OK)
        return 0;
    return rssi;
}
