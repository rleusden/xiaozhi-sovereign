#pragma once
#include "endpoint.h"
#include "conversation.h"
#include "resample.h"
#include "esp_crt_bundle.h"
#include "esp_http_client.h"
#include "esp_websocket_client.h"
#include "esp_opus_enc.h"
#include "esp_opus_dec.h"
#include "esp_mac.h"
#include "cJSON.h"
#include "freertos/queue.h"
#include <ctime>
#include "freertos/task.h"
#include "esp_heap_caps.h"
#include <memory>
#include <string>

namespace harry {
using Json = std::unique_ptr<cJSON, decltype(&cJSON_Delete)>;
static cJSON* get(cJSON* obj,const char* key) {return cJSON_GetObjectItemCaseSensitive(obj,key);}
static const char* str(cJSON* obj,const char* key) {
    auto s=cJSON_GetStringValue(get(obj,key));
    return s ? s : "";
}
static bool number(cJSON* obj,const char* key,int value) {
    return cJSON_GetNumberValue(get(obj,key))==value;
}
static constexpr char hello[] = R"({"type":"hello","version":1,"transport":"websocket","audio_params":{"format":"opus","sample_rate":16000,"channels":1,"frame_duration":60}})";
static bool accept_hello(cJSON* root, char* id) {
    auto a=get(root,"audio_params");
    auto sid=str(root,"session_id");
    if (strcmp(str(root,"type"),"hello") || !number(root,"version",1) ||
        strcmp(str(root,"transport"),"websocket") || strcmp(str(a,"format"),"opus") ||
        !number(a,"sample_rate",24000) || !number(a,"channels",1) ||
        !number(a,"frame_duration",60) || strlen(sid)!=36 ||
        strspn(sid,"abcdefABCDEF0123456789-")!=36) return false;
    memcpy(id,sid,37);
    return true;
}

static std::string auth_headers() {
    esp_http_client_config_t cfg{};
    cfg.url=bootstrap_url;
    cfg.crt_bundle_attach=esp_crt_bundle_attach;
    cfg.timeout_ms=5000;
    cfg.disable_auto_redirect=true;
    if (strncmp(bootstrap_url,"https://",8) || strncmp(allowed_socket,"wss://",6)) return {};
    time_t ts=time(nullptr);
    struct tm utc{};
    char stamp[32]{};
    gmtime_r(&ts,&utc);
    strftime(stamp,sizeof(stamp),"%Y-%m-%dT%H:%M:%SZ",&utc);
    printf("HTTPS %s UTC=%s\n",bootstrap_url,stamp);
    auto h=esp_http_client_init(&cfg);
    if (!h) return {};
    esp_http_client_set_method(h,HTTP_METHOD_POST);
    esp_http_client_set_header(h,"Content-Type","application/json");
    char response[3073]{};
    int n=-1;
    if (esp_http_client_open(h,2)==ESP_OK && esp_http_client_write(h,"{}",2)==2 &&
        esp_http_client_fetch_headers(h)>=0 && esp_http_client_get_status_code(h)==200) {
        n=esp_http_client_read_response(h,response,sizeof(response)-1);
        if (!esp_http_client_is_complete_data_received(h)) n=-1;
    }
    if (n<=0) {
        int tls=0, flags=0;
        auto err=esp_http_client_get_and_clear_last_tls_error(h,&tls,&flags);
        printf("HTTPS failure status=%d esp=%s tls=%d verify_flags=0x%x\n",
               esp_http_client_get_status_code(h),esp_err_to_name(err),tls,unsigned(flags));
    }
    esp_http_client_cleanup(h);
    if (n<=0) { puts("Bootstrap failed: verify TLS, DNS and OTA path"); return {}; }
    Json root(cJSON_Parse(response),cJSON_Delete);
    auto ws=get(root.get(),"websocket");
    auto token=str(ws,"token");
    if (!number(ws,"version",1) || strcmp(str(ws,"url"),allowed_socket)) {
        puts("Unexpected bootstrap version or WSS endpoint. Check endpoint.h"); return {};
    }
    if (!*token || strlen(token)>512 || strpbrk(token,"\r\n")) return {};
    uint8_t mac[6]{};
    if (esp_read_mac(mac,ESP_MAC_WIFI_STA)!=ESP_OK) return {};
    char id[18];
    snprintf(id,sizeof(id),"%02x:%02x:%02x:%02x:%02x:%02x",mac[0],mac[1],mac[2],mac[3],mac[4],mac[5]);
    printf("Device-Id %s\n",id);
    return std::string("Protocol-Version: 1\r\nDevice-Id: ")+id+
        "\r\nClient-Id: dobi-"+id+"\r\nAuthorization: Bearer "+token+"\r\n";
}

struct Packet { int op,len; char data[1537]; };
struct Session {
    esp_websocket_client_handle_t ws=nullptr;
    QueueHandle_t q=xQueueCreate(12,sizeof(Packet));
    std::atomic<bool> connected{false}, failed{false};
    std::atomic<bool> closed{false};
    std::atomic<unsigned> waits{0};
    Packet incoming{};
    char sid[37]{};
    bool started=false;
    ~Session() {
        if (ws) {
            if (started) esp_websocket_client_stop(ws);
            esp_websocket_client_destroy(ws);
        }
        if (q) vQueueDelete(q);
    }
    static void event(void* arg,esp_event_base_t,int32_t id,void* raw) {
        auto& self=*static_cast<Session*>(arg);
        if (id==WEBSOCKET_EVENT_CONNECTED) {
            self.connected=true;
            puts("WSS connected");
        }
        if (id==WEBSOCKET_EVENT_ERROR && raw) {
            puts("WSS transport error (see preceding driver log)");
        }
        if (id==WEBSOCKET_EVENT_DISCONNECTED || id==WEBSOCKET_EVENT_ERROR ||
            id==WEBSOCKET_EVENT_CLOSED) {
            self.closed=true;
            self.failed=true;
        }
        if (id!=WEBSOCKET_EVENT_DATA || self.failed) return;
        auto& d=*static_cast<esp_websocket_event_data_t*>(raw);
        if (d.op_code>=8) return;
        if (!d.fin || d.payload_offset<0 || d.payload_len>1536 ||
            d.payload_offset>d.payload_len-d.data_len ||
            d.data_len<=0 || d.data_len>1536 || (d.op_code!=1 && d.op_code!=2)) {
            printf("RX invalid op=%d len=%d fin=%d\n",int(d.op_code),int(d.payload_len),int(d.fin));
            self.failed=true; return;
        }
        Packet& packet=self.incoming;
        if (d.payload_offset==0) { packet.op=d.op_code; packet.len=0; }
        if (packet.len!=d.payload_offset || packet.op!=d.op_code) { puts("RX offset mismatch"); self.failed=true; return; }
        memcpy(packet.data+packet.len,d.data_ptr,d.data_len);
        packet.len+=d.data_len;
        if (packet.len<d.payload_len) return;
        packet.data[packet.len]=0;
        if (xQueueSend(self.q,&packet,0)!=pdTRUE) {
            // Let playback catch up. Bound callback time even if playback stops.
            ++self.waits;
            if (xQueueSend(self.q,&packet,pdMS_TO_TICKS(500))!=pdTRUE) {
                puts("RX queue full after 500 ms");
                self.failed=true;
            }
        }
    }
    bool alive() {
        if (failed || !online || manual_pending || limits.due(now_ms())!=Limit::none) return false;
        bool tap=poll_key();
        return !manual_pending && !tap;
    }
    bool send(const char* body) {
        int n=strlen(body);
        return esp_websocket_client_send_text(ws,body,n,pdMS_TO_TICKS(2000))==n;
    }
    bool control(const char* state) {
        char msg[160];
        snprintf(msg,sizeof(msg),R"({"type":"listen","state":"%s","mode":"manual","session_id":"%s"})",state,sid);
        return send(msg);
    }
    bool open() {
        if (!q) return false;
        auto headers=auth_headers();
        if (headers.empty() || !alive()) return false;
        esp_websocket_client_config_t cfg{};
        printf("Bootstrap OK. WSS %s\n",allowed_socket);
        cfg.uri=allowed_socket;
        cfg.headers=headers.c_str();
        cfg.crt_bundle_attach=esp_crt_bundle_attach;
        cfg.disable_auto_reconnect=true;
        cfg.network_timeout_ms=5000;
        cfg.task_stack=6144;
        cfg.buffer_size=2048;
        ws=esp_websocket_client_init(&cfg);
        if (!ws || esp_websocket_register_events(ws,WEBSOCKET_EVENT_ANY,event,this)!=ESP_OK ||
            esp_websocket_client_start(ws)!=ESP_OK) return false;
        started=true;
        auto deadline=now_ms()+10000;
        while (!connected && now_ms()<deadline && alive()) wait_ms(20);
        if (!connected || !alive() || !send(hello)) return false;
        Packet packet{};
        while (now_ms()<deadline && alive()) {
            if (xQueueReceive(q,&packet,pdMS_TO_TICKS(30))!=pdTRUE) continue;
            Json root(cJSON_Parse(packet.data),cJSON_Delete);
            return packet.op==1 && accept_hello(root.get(),sid);
        }
        return false;
    }
};

struct Encoder {
    void* handle=nullptr;
    ~Encoder(){ if (handle) esp_opus_enc_close(handle); }
};
struct Decoder {
    void* handle=nullptr;
    ~Decoder(){ if (handle) esp_opus_dec_close(handle); }
};
struct AudioGuard {
    bool output;
    ~AudioGuard() {
        if (output) {
            gpio_set_level(AUDIO_CODEC_PA_PIN,0);
            codec->EnableOutput(false);
        } else codec->EnableInput(false);
    }
};
static void audio_memory(const char* stage) {
    printf("MEM %s task=%s stack_min=%u heap=%u largest=%u\n",stage,
           pcTaskGetName(nullptr),unsigned(uxTaskGetStackHighWaterMark(nullptr)),
           unsigned(heap_caps_get_free_size(MALLOC_CAP_8BIT)),
           unsigned(heap_caps_get_largest_free_block(MALLOC_CAP_8BIT)));
    fflush(stdout);
}
static bool record(Session& s) {
    Encoder enc;
    esp_opus_enc_config_t cfg{};
    cfg.sample_rate=16000;
    cfg.channel=1;
    cfg.bits_per_sample=16;
    cfg.bitrate=20000;
    cfg.frame_duration=ESP_OPUS_ENC_FRAME_DURATION_60_MS;
    cfg.application_mode=ESP_OPUS_ENC_APPLICATION_VOIP;
    cfg.complexity=0;
    if (esp_opus_enc_open(&cfg,sizeof(cfg),&enc.handle)!=0) return false;
    int input=0,output=0;
    if (esp_opus_enc_get_frame_size(enc.handle,&input,&output)!=0 ||
        input!=1920 || output<=0 || output>4096 || !init_audio()) return false;
    std::vector<int16_t> pcm(1440);
    // Single app_main recording session. Keep scratch space off the Opus call stack.
    alignas(4) static int16_t mono[960];
    alignas(4) static uint8_t bytes[4096];
    Downsample filter;
    if (!s.alive() || !s.control("start") || !s.alive()) return false;
    AudioGuard guard{false};
    show(Eyes::red);
    codec->EnableInput(true);
    puts("REC red: speak now, tap to finish (max 7.98 s)");
    int frames=0;
    unsigned max_write=0,slow=0;
    int64_t end=now_ms()+7980;
    while (now_ms()<end && frames<133 && online && !s.failed &&
           limits.due(now_ms())==Limit::none) {
        if (poll_key() || manual_pending) break;
        if (!frames) audio_memory("input");
        if (!codec->InputData(pcm)) return false;
        if (!frames) audio_memory("resample");
        filter.process(pcm.data(),mono);
        esp_audio_enc_in_frame_t in{};
        in.buffer=reinterpret_cast<uint8_t*>(mono);
        in.len=sizeof(mono);
        esp_audio_enc_out_frame_t out{};
        out.buffer=bytes;
        out.len=sizeof(bytes);
        if (!frames) audio_memory("encode");
        if (esp_opus_enc_process(enc.handle,&in,&out)!=0 || out.encoded_bytes==0 ||
            out.encoded_bytes>1275 || manual_pending || limits.due(now_ms())!=Limit::none) return false;
        if (!frames) audio_memory("send");
        int n=out.encoded_bytes;
        const auto begin_write=now_ms();
        const int sent=esp_websocket_client_send_bin(s.ws,reinterpret_cast<char*>(bytes),n,pdMS_TO_TICKS(2000));
        const unsigned elapsed=unsigned(now_ms()-begin_write);
        if (elapsed>max_write) max_write=elapsed;
        if (elapsed>=60) ++slow;
        if (sent!=n) {
            printf("TX failed frame=%d sent=%d expected=%d elapsed_ms=%u\n",frames+1,sent,n,elapsed);
            return false; // Never resend an ambiguous partial frame.
        }
        if (!frames) audio_memory("sent");
        ++frames;
    }
    codec->EnableInput(false);
    show(Eyes::blue);
    audio_memory("record-end");
    printf("Sent %d Opus frames max_write_ms=%u writes_ge_60ms=%u\n",frames,max_write,slow);
    return frames && !manual_pending && !s.failed && online &&
           limits.due(now_ms())==Limit::none && s.control("stop");
}

static bool reply(Session& s) {
    Decoder dec;
    esp_opus_dec_cfg_t cfg{};
    cfg.sample_rate=24000;
    cfg.channel=1;
    cfg.frame_duration=ESP_OPUS_DEC_FRAME_DURATION_60_MS;
    if (esp_opus_dec_open(&cfg,sizeof(cfg),&dec.handle)!=0) return false;
    AudioGuard guard{true};
    Packet p{};
    bool tts=false,playing=false;
    int64_t deadline=now_ms()+45000;
    std::vector<int16_t> samples(1440);
    unsigned frames=0,peak=0;
    auto finish=[&](const char* reason,bool ok=false) {
        printf("TTS end=%s frames=%u peak=%u/12 waits=%u\n",reason,frames,peak,s.waits.load());
        return ok;
    };
    while (now_ms()<deadline) {
        if (manual_pending || limits.due(now_ms())!=Limit::none || poll_key())
            return finish("button-or-limit");
        // A terminal socket event may follow tts/stop before playback catches up.
        if (s.failed && !s.closed) return finish("rx-error");
        if ((s.closed || !online) && !uxQueueMessagesWaiting(s.q))
            return finish("disconnected");
        if (xQueueReceive(s.q,&p,pdMS_TO_TICKS(30))!=pdTRUE) continue;
        unsigned depth=1u+uxQueueMessagesWaiting(s.q);
        if (depth>12) depth=12;
        if (depth>peak) peak=depth;
        if (p.op==1) {
            Json root(cJSON_Parse(p.data),cJSON_Delete);
            if (strcmp(str(root.get(),"session_id"),s.sid)) return finish("session-id");
            if (strcmp(str(root.get(),"type"),"tts")) continue;
            auto state=str(root.get(),"state");
            if (!strcmp(state,"start")) tts=true;
            if (!strcmp(state,"stop")) { wait_ms(120); return finish("stop",playing); }
            continue;
        }
        if (!tts) return finish("audio-before-start");
        esp_audio_dec_in_raw_t raw{};
        raw.buffer=reinterpret_cast<uint8_t*>(p.data);
        raw.len=p.len;
        esp_audio_dec_out_frame_t out{};
        out.buffer=reinterpret_cast<uint8_t*>(samples.data());
        out.len=2880;
        esp_audio_dec_info_t info{};
        if (!playing) audio_memory("decode");
        auto rc=esp_opus_dec_decode(dec.handle,&raw,&out,&info);
        if (rc!=0 || out.decoded_size!=2880) {
            printf("Opus rc=%d packet=%d pcm=%u\n",int(rc),p.len,unsigned(out.decoded_size));
            return finish("decode");
        }
        if (!playing) {
            audio_memory("decoded");
            if (!init_audio()) return finish("audio-init");
            codec->EnableOutput(true);
            if (!codec->output_enabled()) return finish("output");
            show(Eyes::green);
            gpio_set_level(AUDIO_CODEC_PA_PIN,1);
            wait_ms(40);
            playing=true;
        }
        codec->OutputData(samples);
        ++frames;
    }
    return finish("timeout");
}

// Called only by app_main. Preserve the command that ended the wait.
static int pending_command=-1;
static bool follow_up(Session& s) {
    show(Eyes::blue);
    const FollowUp window{now_ms()};
    puts("WSS idle 30s | mic off | tap or v: next turn | ESC: close");
    for (;;) {
        const auto ms=now_ms();
        if (s.failed || !online || manual_pending || limits.due(ms)!=Limit::none) {
            puts("WSS wait stopped: connection or local limit");
            return false;
        }
        if (ms-window.since>=FollowUp::idle_ms) {
            puts("WSS idle timeout 30s");
            return false;
        }
        const bool tap=poll_key();
        clearerr(stdin);
        const int ch=getchar();
        switch (window.decide(now_ms(),!manual_pending && !s.failed && online,tap,ch)) {
            case NextTurn::record:
                limits.activity(now_ms());
                puts("WSS reuse");
                return true;
            case NextTurn::menu:
                pending_command=ch;
                return false;
            case NextTurn::timeout:
                puts("WSS idle timeout 30s");
                return false;
            case NextTurn::cancel: return false;
            case NextTurn::wait: break;
        }
        wait_ms(10);
    }
}

static void talk(bool probe) {
    if (!online) { speak(false); return; }
    if (time(nullptr)<1704067200) { puts("Waiting for SNTP. Try again after clock sync."); return; }
    show(Eyes::blue);
    puts("HTTPS bootstrap -> WSS");
    struct RadioGuard {
        wifi_ps_type_t saved{};
        bool restore=false;
        RadioGuard() {
            if (esp_wifi_get_ps(&saved)==ESP_OK && saved!=WIFI_PS_NONE) {
                restore=esp_wifi_set_ps(WIFI_PS_NONE)==ESP_OK;
                if (!restore) puts("WiFi PS change failed");
            }
        }
        ~RadioGuard() {
            if (restore && esp_wifi_set_ps(saved)!=ESP_OK) puts("WiFi PS restore failed");
        }
    } radio;
    Session s;
    if (!s.open()) { puts("Gateway setup failed or cancelled. Check endpoint, allowlist, time and TLS."); return; }
    puts("Gateway hello OK: Opus 16 -> 24 kHz");
    if (probe) return;
    unsigned turn=0;
    run_conversation([&]() {
        printf("WSS turn=%u\n",++turn);
        if (record(s)) return true;
        puts("Recording or uplink stopped");
        return false;
    },[&]() {
        if (!reply(s)) { puts("Reply incomplete"); return false; }
        puts("Reply complete");
        return true;
    },[&]() { return follow_up(s); });
    if (!s.failed && online && !manual_pending && limits.due(now_ms())==Limit::none &&
        esp_websocket_client_is_connected(s.ws)) {
        if (esp_websocket_client_close(s.ws,pdMS_TO_TICKS(700))==ESP_OK)
            s.started=false;
    }
    printf("WSS session ending turns=%u\n",turn);
}
} // namespace harry
