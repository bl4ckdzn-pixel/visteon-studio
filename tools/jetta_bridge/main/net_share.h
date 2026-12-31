// Wi-Fi handed to the radio as a USB network card (NCM). Two ways, chosen by
// what the owner wrote to the flash: this board is the access point that the
// phone joins (mirroring), or it joins the phone's own (internet).
// 5532 loads usbnet and cdc_ncm at boot, so the radio needs no new driver.
// Frames pass untouched. This board takes no address and opens no port.
// It has nothing to do with the CAN side, which stays listen only.
#ifndef NET_SHARE_H
#define NET_SHARE_H
#include <string.h>
#include "esp_event.h"
#include "esp_mac.h"
#include "esp_private/wifi.h"
#include "esp_wifi.h"
#include "nvs.h"
#include "tinyusb_net.h"

static volatile bool net_up;
static wifi_interface_t net_side=WIFI_IF_STA;
static bool net_text(nvs_handle_t store,const char *key,uint8_t *to,size_t size,size_t least) {
    return store && nvs_get_str(store,key,(char *)to,&size)==ESP_OK && size>least;
}
static esp_err_t net_from_radio(void *data,uint16_t n,void *c) {
    (void)c;
    if(net_up)esp_wifi_internal_tx(net_side,data,n);
    return ESP_OK;
}
static void net_free(void *frame,void *c) {(void)c;esp_wifi_internal_free_rx_buffer(frame);}
static esp_err_t net_to_radio(void *data,uint16_t n,void *frame) {
    if(tinyusb_net_send_sync(data,n,frame,pdMS_TO_TICKS(100))!=ESP_OK)esp_wifi_internal_free_rx_buffer(frame);
    return ESP_OK;
}
static void net_event(void *c,esp_event_base_t base,int32_t id,void *d) {
    (void)c;(void)base;(void)d;
    if(id==WIFI_EVENT_AP_START){esp_wifi_internal_reg_rxcb(WIFI_IF_AP,net_to_radio);net_up=true;}
    else if(id==WIFI_EVENT_AP_STOP){net_up=false;esp_wifi_internal_reg_rxcb(WIFI_IF_AP,NULL);}
    else if(id==WIFI_EVENT_STA_CONNECTED){esp_wifi_internal_reg_rxcb(ESP_IF_WIFI_STA,net_to_radio);net_up=true;}
    else if(id==WIFI_EVENT_STA_DISCONNECTED){
        net_up=false;esp_wifi_internal_reg_rxcb(ESP_IF_WIFI_STA,NULL);
        esp_wifi_connect();
    }
}
static esp_err_t net_usb(void) {
    tinyusb_net_config_t n={.on_recv_callback=net_from_radio,.free_tx_buffer=net_free};
    esp_read_mac(n.mac_addr,ESP_MAC_WIFI_STA);
    return tinyusb_net_init(TINYUSB_USBDEV_0,&n);
}
// An open access point is never offered: WPA2 needs at least 8 characters.
static bool net_own(nvs_handle_t store) {
    uint8_t name[33]={0},word[65]={0};
    return net_text(store,"apssid",name,sizeof name-1,1) && net_text(store,"appass",word,sizeof word-1,8);
}
// Names and passwords come from the flash, written over the cable by the owner:
// "apssid" and "appass" for the access point, "ssid" and "pass" for the phone's.
// The access point wins. Without any of them the radio side stays off.
// A failure here never stops the car readings.
static esp_err_t net_wifi(nvs_handle_t store) {
    wifi_config_t w={0};
    const bool own=net_own(store);
    if(own){
        net_text(store,"apssid",w.ap.ssid,sizeof w.ap.ssid,1);
        net_text(store,"appass",w.ap.password,sizeof w.ap.password,8);
        w.ap.ssid_len=strlen((char *)w.ap.ssid);
        w.ap.channel=6;w.ap.max_connection=2;w.ap.authmode=WIFI_AUTH_WPA2_PSK;
        net_side=WIFI_IF_AP;
    }else{
        if(!net_text(store,"ssid",w.sta.ssid,sizeof w.sta.ssid,1) ||
           !net_text(store,"pass",w.sta.password,sizeof w.sta.password,0))return ESP_ERR_NOT_FOUND;
        w.sta.threshold.authmode=WIFI_AUTH_WPA2_PSK;
    }
    const wifi_init_config_t init=WIFI_INIT_CONFIG_DEFAULT();
    esp_err_t e=esp_event_loop_create_default();
    if(e==ESP_OK)e=esp_wifi_init(&init);
    if(e==ESP_OK)e=esp_wifi_set_storage(WIFI_STORAGE_RAM);
    if(e==ESP_OK)e=esp_event_handler_register(WIFI_EVENT,ESP_EVENT_ANY_ID,net_event,NULL);
    if(e==ESP_OK)e=esp_wifi_set_mode(own?WIFI_MODE_AP:WIFI_MODE_STA);
    if(e==ESP_OK)e=esp_wifi_set_config(net_side,&w);
    if(e==ESP_OK)e=esp_wifi_start();
    return e==ESP_OK && !own?esp_wifi_connect():e;
}
#endif
