// JADENS C10 4x6 AirPrint beta. No scanner, cloud services, OTA or setup on the LAN.
#include "esp_check.h"
#include "esp_log.h"
#include "esp_heap_caps.h"
#include "esp_mac.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "airprint.h"
#include "mdns.h"
#include "printer_driver.h"
#include "usb_printer.h"
#include "wifi.h"
#include <stdio.h>

extern const printer_driver_t jadens_c10_driver;
static const char *TAG = "c10_airprint";
#define NAME "JADENS C10 AirPrint Beta"
#define HOSTNAME "jadens-c10-airprint"
static bool ready(void)
{
    usb_printer_info_t d;
    return !usb_printer_recovery_required() && usb_printer_get_info(&d) && d.vid == 0x353d && d.pid == 0x124d;
}
static void get_status(void *ctx, airprint_status_t *st) { st->connected = ready(); }
static void cancel(void *ctx) { usb_printer_cancel(); }
static int job_open(void *ctx)
{ return ready() && usb_printer_job_begin() == ESP_OK ? 0 : -1; }
static int job_write(void *ctx,const uint8_t *data,size_t len)
{ return usb_printer_write(data,len) == ESP_OK ? 0 : -1; }
static int job_sync(void *ctx,const char *what) { return usb_printer_flush() == ESP_OK ? 0 : -1; }
static void job_close(void *ctx,bool ok)
{
    if (!ok) usb_printer_cancel();
    usb_printer_job_end();
}
static char uuid[40];
static airprint_config_t cfg = {
    .name=NAME,.make_model="JADENS C10",.uuid=uuid,.device_id="MFG:JADENS;MDL:C10;CMD:URF,PWG;CLS:PRINTER;",
    .port=631,.driver=&jadens_c10_driver,.get_status=get_status,.job_cancel=cancel,
    .job_open=job_open,.job_write=job_write,.job_sync=job_sync,.job_close=job_close,
};
static esp_err_t announce(void)
{
    char urf[64];
    printer_driver_urf(&jadens_c10_driver,urf,sizeof(urf));
    mdns_txt_item_t txt[] = {
        {"txtvers","1"},{"qtotal","1"},{"rp","ipp/print"},{"ty","JADENS C10"},
        {"product","(JADENS C10)"},{"priority","50"},{"pdl",AIRPRINT_PDL},{"URF",urf},
        {"UUID",uuid},{"Color","F"},{"Duplex","F"},{"Copies","F"},
        {"PaperMax","<legal-A4"},{"kind","label"},{"usb_MFG","JADENS"},{"usb_MDL","C10"},
        {"air","none"},{"Transparent","T"},{"Binary","T"},
    };
    ESP_RETURN_ON_ERROR(mdns_service_add(NAME,"_ipp","_tcp",631,txt,sizeof(txt)/sizeof(txt[0])),TAG,"add IPP");
    esp_err_t err = mdns_service_subtype_add_for_host(NAME,"_ipp","_tcp",NULL,"_universal");
    if (err != ESP_OK) mdns_service_remove("_ipp","_tcp");
    return err;
}
void app_main(void)
{
    puts("Freenove FNK0085B / C10 AirPrint beta 0.2.2");
    if (heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM) < 512*1024) {
        ESP_LOGE(TAG,"PSRAM unavailable; printing disabled");
        return;
    }
    uint8_t mac[6];
    ESP_ERROR_CHECK(esp_read_mac(mac,ESP_MAC_WIFI_STA));
    snprintf(uuid,sizeof(uuid),"891d0680-ff2d-44bd-a027-%02x%02x%02x%02x%02x%02x",mac[0],mac[1],mac[2],mac[3],mac[4],mac[5]);
    esp_err_t wifi = wifi_start(HOSTNAME);
    if (wifi == ESP_ERR_NOT_FOUND) return; // UART provisioning task stays up until restart.
    if (wifi != ESP_OK || usb_printer_start(NULL) != ESP_OK ||
        mdns_init() != ESP_OK || mdns_hostname_set(HOSTNAME) != ESP_OK) {
        ESP_LOGE(TAG,"Startup failed; use UART diagnostics or power-cycle after correcting the error");
        return;
    }
    if (airprint_start(&cfg) != 0) {
        ESP_LOGE(TAG,"IPP listener failed");
        return;
    }
    bool listed=false;
    for (;;) {
        bool available=wifi_connected() && ready();
        if (available && !listed && announce()==ESP_OK) {
            listed=true;
            ESP_LOGI(TAG,"AirPrint ready: " NAME);
        } else if (!available && listed) {
            mdns_service_remove("_ipp","_tcp");
            listed=false;
        }
        vTaskDelay(pdMS_TO_TICKS(500));
    }
}
