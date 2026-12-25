#pragma once
#include "esp_http_server.h"
#include "esp_random.h"
#include "nvs.h"
#include "cJSON.h"
#include "freertos/queue.h"

namespace portal {
static QueueHandle_t submitted;
static httpd_handle_t server;
static int64_t deadline;
static esp_netif_t* ap;
static const char page[] = R"HTML(<!doctype html><html lang="nl"><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Handige Harry</title><style>
body{background:#102438;color:#f5fbff;font:17px system-ui;margin:12vh auto;width:min(90%,400px)}
input,button{box-sizing:border-box;width:100%;padding:12px;border:0;border-radius:8px;font:inherit;margin:8px 0 22px}
button{background:#ffc74f;font-weight:700}</style>
<h1>Handige Harry</h1><p>Kies je 2,4 GHz-netwerk. Na een geslaagde verbinding onthoud ik het op dit apparaat.</p>
<form id="f" autocomplete="off">
<label>Netwerknaam<input id="s" required maxlength="32"></label>
<label>Wachtwoord<input id="p" type="password" required minlength="8" maxlength="63"></label>
<button>Verbind met wifi</button></form><p id="msg"></p>
<script>document.querySelector('#f').onsubmit=async e=>{
e.preventDefault();const m=document.querySelector('#msg');
try{const r=await fetch('/join',{method:'POST',headers:{'Content-Type':'application/json'},
body:JSON.stringify({ssid:document.querySelector('#s').value,password:document.querySelector('#p').value})});
m.textContent=await r.text()}catch{m.textContent='Controleer de blauwe ogen van Harry.'}
}</script></html>)HTML";

static esp_err_t serve(httpd_req_t* r) {
    httpd_resp_set_hdr(r,"Cache-Control","no-store");
    if (r->method==HTTP_GET) return httpd_resp_send(r,page,HTTPD_RESP_USE_STRLEN);
    char body[640]{},type[40]{};
    if (!r->content_len || r->content_len>=sizeof(body) ||
        httpd_req_get_hdr_value_str(r,"Content-Type",type,sizeof(type))!=ESP_OK ||
        strcmp(type,"application/json")) return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Ongeldige invoer");
    size_t n=0;
    while(n<r->content_len) {
        int got=httpd_req_recv(r,body+n,r->content_len-n);
        if(got<=0) return ESP_FAIL;
        n+=got;
    }
    auto root=cJSON_Parse(body);
    const char* ssid=cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(root,"ssid"));
    const char* pass=cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(root,"password"));
    wifi_config_t cfg{};
    bool ok=ssid && pass && *ssid && strlen(ssid)<=32 && strlen(pass)>=8 && strlen(pass)<=63;
    if(ok){
        memcpy(cfg.sta.ssid,ssid,strlen(ssid));
        memcpy(cfg.sta.password,pass,strlen(pass));
        cfg.sta.threshold.authmode=WIFI_AUTH_WPA2_PSK;
    }
    cJSON_Delete(root);
    if(!ok || xQueueSend(submitted,&cfg,0)!=pdTRUE)
        return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Controleer netwerknaam en wachtwoord.");
    return httpd_resp_sendstr(r,"Ontvangen. Het portaal sluit. Continu blauw betekent verbonden.");
}
static void close() {
    if (server) { httpd_stop(server); server=nullptr; }
    esp_wifi_set_mode(WIFI_MODE_STA);
    if (submitted) xQueueReset(submitted);
}
static void open() {
    if (server) return;
    if (!ap) ap=esp_netif_create_default_wifi_ap();
    if (!submitted) submitted=xQueueCreate(1,sizeof(wifi_config_t));
    if (!ap || !submitted) return;
    wifi_config_t cfg{};
    strcpy(reinterpret_cast<char*>(cfg.ap.ssid),"DoBi-Harry");
    auto pass=reinterpret_cast<char*>(cfg.ap.password);
    snprintf(pass,64,"%08lx%08lx",(unsigned long)esp_random(),(unsigned long)esp_random());
    cfg.ap.authmode=WIFI_AUTH_WPA2_PSK;
    cfg.ap.max_connection=1;
    cfg.ap.channel=6;
    if (esp_wifi_set_mode(WIFI_MODE_AP)!=ESP_OK ||
        esp_wifi_set_config(WIFI_IF_AP,&cfg)!=ESP_OK) { close(); return; }
    #pragma GCC diagnostic push
    #pragma GCC diagnostic ignored "-Wmissing-field-initializers"
    httpd_config_t hc=HTTPD_DEFAULT_CONFIG();
    #pragma GCC diagnostic pop
    hc.stack_size=5120;
    hc.recv_wait_timeout=3;
    httpd_uri_t home{},join{};
    home.uri="/"; home.method=HTTP_GET; home.handler=serve;
    join.uri="/join"; join.method=HTTP_POST; join.handler=serve;
    if(httpd_start(&server,&hc)!=ESP_OK || httpd_register_uri_handler(server,&home)!=ESP_OK ||
        httpd_register_uri_handler(server,&join)!=ESP_OK) {close();return;}
    deadline=now_ms()+180000;
    printf("Private setup: DoBi-Harry | WPA2 %s | http://192.168.4.1/ | 180 s\n",pass);
}
} // namespace portal
