#pragma once
#include "nvs.h"
struct Credentials {
    uint8_t ssid[32],pass[64];
};
static bool stored(wifi_config_t* cfg,bool write) {
    nvs_handle_t n;
    if(nvs_open("dobi05",write?NVS_READWRITE:NVS_READONLY,&n)!=ESP_OK) return false;
    Credentials c{};
    size_t size=sizeof(c);
    bool ok=false;
    if(!cfg) {
        auto err=nvs_erase_key(n,"wifi");
        ok=(err==ESP_OK || err==ESP_ERR_NVS_NOT_FOUND) && nvs_commit(n)==ESP_OK;
    } else if(write) {
        memcpy(c.ssid,cfg->sta.ssid,sizeof(c.ssid));
        memcpy(c.pass,cfg->sta.password,sizeof(c.pass));
        ok=nvs_set_blob(n,"wifi",&c,size)==ESP_OK && nvs_commit(n)==ESP_OK;
    } else if(nvs_get_blob(n,"wifi",&c,&size)==ESP_OK && size==sizeof(c) && c.ssid[0] && !c.pass[63]){
        memcpy(cfg->sta.ssid,c.ssid,sizeof(c.ssid));
        memcpy(cfg->sta.password,c.pass,sizeof(c.pass));
        cfg->sta.threshold.authmode=WIFI_AUTH_WPA2_PSK;
        ok=true;
    }
    nvs_close(n);
    return ok;
}
