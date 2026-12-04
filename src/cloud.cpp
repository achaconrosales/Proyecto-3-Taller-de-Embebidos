#include "node.h"
#include "control.h"
#include "settings.h"
#include <WiFi.h>
#include <mqtt_client.h>
#include <esp_crt_bundle.h>
#include <esp_task_wdt.h>
#include <cJSON.h>
#include <sys/time.h>

static esp_mqtt_client_handle_t client;
static std::atomic_int confirmed{-1};
static constexpr char requestPrefix[]="v1/devices/me/rpc/request/";
static constexpr char attributeTopic[]="v1/devices/me/attributes";
static History<Record,300> history;

static void incoming(esp_mqtt_event_handle_t event) {
    if (event->data_len != event->total_data_len || event->data_len > 512 || !event->topic) return;
    String topic(event->topic,event->topic_len);
    cJSON *body=cJSON_ParseWithLength(event->data,event->data_len);
    if (!body) return;
    Command cmd{Invalid,0,{}};
    const cJSON *value=nullptr;
    if (topic.startsWith(requestPrefix)) {
        String id=topic.substring(strlen(requestPrefix));
        if (!id.length() || id.length()>=sizeof(cmd.id) || id.indexOf('/')>=0) {cJSON_Delete(body); return;}
        strlcpy(cmd.id,id.c_str(),sizeof(cmd.id));
        const char *method=cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(body,"method"));
        value=cJSON_GetObjectItemCaseSensitive(body,"params");
        if (method && strcmp(method,"setRele")==0 && cJSON_IsBool(value)) { cmd.action=SetRelay; cmd.value=cJSON_IsTrue(value); }
        else if (method && strcmp(method,"getRele")==0) cmd.action=GetRelay;
        else if (method && strcmp(method,"silenciarAlarma")==0) cmd.action=Silence;
        else if (method && strcmp(method,"setUmbral")==0) cmd.action=SetHigh;
    } else if (topic==attributeTopic || topic=="v1/devices/me/attributes/response/1") {
        auto shared=cJSON_GetObjectItemCaseSensitive(body,"shared");
        value=cJSON_GetObjectItemCaseSensitive(shared ? shared : body,"umbral"); cmd.action=SetHigh;
    }
    if (cmd.action==SetHigh) {
        if(cJSON_IsNumber(value) && value->valuedouble>=3 && value->valuedouble<=40) cmd.value=value->valuedouble;
        else cmd.action=Invalid;
    }
    if ((cmd.id[0] || cmd.action!=Invalid) && !xQueueSend(commands,&cmd,0)) ++losses;
    cJSON_Delete(body);
}

static void mqttEvent(void *,esp_event_base_t,int32_t kind,void *data) {
    auto event=static_cast<esp_mqtt_event_handle_t>(data);
    switch(kind) {
        case MQTT_EVENT_CONNECTED:
            esp_mqtt_client_subscribe(event->client,"v1/devices/me/rpc/request/+",1);
            esp_mqtt_client_subscribe(event->client,attributeTopic,1);
            esp_mqtt_client_subscribe(event->client,"v1/devices/me/attributes/response/+",1);
            esp_mqtt_client_enqueue(event->client,"v1/devices/me/attributes/request/1","{\"sharedKeys\":\"umbral\"}",0,0,0,true);
            xEventGroupSetBits(network,2); break;
        case MQTT_EVENT_DISCONNECTED: xEventGroupClearBits(network,2); break;
        case MQTT_EVENT_PUBLISHED: confirmed=event->msg_id; break;
        case MQTT_EVENT_DATA: incoming(event); break;
    }
}

void communications(void *) {
    esp_task_wdt_add(nullptr);
    bool configured=WIFI_SSID[0] && TB_TOKEN[0];
    if(configured) {
        WiFi.persistent(false); WiFi.mode(WIFI_STA); WiFi.setAutoReconnect(false);
        WiFi.setSleep(false);
        WiFi.onEvent([](arduino_event_id_t event){
            if(event==ARDUINO_EVENT_WIFI_STA_GOT_IP) xEventGroupSetBits(network,1);
            if(event==ARDUINO_EVENT_WIFI_STA_DISCONNECTED) xEventGroupClearBits(network,3);
        });
        WiFi.begin(WIFI_SSID,WIFI_PASSWORD); configTime(0,0,"pool.ntp.org","time.google.com");
    } else Serial.println("Modo sin credenciales: control local y respaldo activos");
    uint32_t retry=millis()+1000, backoff=1000;
    for (;;) {
        auto status=xEventGroupGetBits(network);
        if(configured && !(status&1) && int32_t(millis()-retry)>=0) {
            WiFi.reconnect(); backoff=std::min<uint32_t>(8000,backoff*2); retry=millis()+backoff;
        }
        if(status&1) { backoff=1000; retry=millis()+1000; }
        if((status&1) && !client && time(nullptr)>1700000000) {
            esp_mqtt_client_config_t config{};
            config.broker.address.uri="mqtts://" TB_HOST ":8883";
            config.broker.verification.crt_bundle_attach=esp_crt_bundle_attach;
            config.credentials.username=TB_TOKEN; config.network.reconnect_timeout_ms=2000;
            config.buffer.size=8192; config.outbox.limit=32768;
            client=esp_mqtt_client_init(&config);
            if(client) { ESP_ERROR_CHECK(esp_mqtt_client_register_event(client,MQTT_EVENT_ANY,mqttEvent,nullptr)); ESP_ERROR_CHECK(esp_mqtt_client_start(client)); }
        }
        digitalWrite(16,(status&2) || ((millis()/500)%2));
        Record record;
        if(xQueueReceive(telemetry,&record,pdMS_TO_TICKS(10)) && !xQueueSend(backup,&record,0)) ++losses;
        Reply reply;
        while(xQueueReceive(replies,&reply,0)) {
            char topic[64]; snprintf(topic,sizeof(topic),"v1/devices/me/rpc/response/%s",reply.id);
            if(!(status&2) || esp_mqtt_client_publish(client,topic,reply.json,0,0,0)<0) ++losses;
        }
        xEventGroupSetBits(health,4); esp_task_wdt_reset();
    }
}

static void appendRecord(cJSON *batch,const Record &rec,int64_t offset) {
    auto item=cJSON_CreateObject(); cJSON_AddItemToArray(batch,item);
    auto values=cJSON_AddObjectToObject(item,"values");
    auto &sample=rec.sample; auto &state=rec.state;
    cJSON_AddNumberToObject(item,"ts",double(offset+sample.uptime));
    auto number=[&](const char *key,double value){ cJSON_AddNumberToObject(values,key,value); };
    if(sample.valid) {number("temp",sample.temp); number("hum",sample.hum);}
    number("dht_ok",sample.valid); number("luz",sample.light); number("puerta",sample.door);
    number("t_puerta_s",sample.seconds); number("inclinaciones",sample.tilts); number("umbral",state.high);
    number("rele",state.relay); number("rele_fb",state.feedback); number("alarma_local",state.alarm);
    cJSON_AddStringToObject(values,"modo",state.manual ? "MANUAL" : "AUTO");
    number("jitter_a_us",sample.jitter); number("exec_a_us",sample.execution);
}

void storage(void *) {
    int inFlight=-1; int64_t lastSent=-1; uint32_t sentAt=0;
    for (;;) {
        Record record;
        if(xQueueReceive(backup,&record,pdMS_TO_TICKS(100))) {
            if(history.count==300) ++losses;
            history.push(record);
        }
        if(inFlight>=0 && confirmed.load()==inFlight) {
            Serial.printf("telemetry ack=%d\n",inFlight);
            while(history.count && history.at(0).sample.uptime<=lastSent) history.pop(1);
            inFlight=-1;
        }
        if(inFlight>=0 && millis()-sentAt>120000 && client && esp_mqtt_client_get_outbox_size(client)==0) inFlight=-1;
        pending=history.count;
        if((xEventGroupGetBits(network)&2) && inFlight<0 && history.count && millis()-sentAt>=1000) {
            timeval utc{}; gettimeofday(&utc,nullptr);
            int64_t offset=int64_t(utc.tv_sec)*1000+utc.tv_usec/1000-esp_timer_get_time()/1000;
            constexpr size_t count=1;
            auto batch=cJSON_CreateArray();
            for(size_t index=0;index<count;++index) appendRecord(batch,history.at(index),offset);
            auto values=cJSON_GetObjectItem(cJSON_GetArrayItem(batch,count-1),"values");
            cJSON_AddNumberToObject(values,"rssi",WiFi.RSSI()); cJSON_AddNumberToObject(values,"buf_pendientes",history.count);
            cJSON_AddNumberToObject(values,"perdidos",losses.load()); cJSON_AddNumberToObject(values,"heap_min",ESP.getMinFreeHeap());
            for(unsigned index=0;index<5;++index) { char key[]="stack_min_A"; key[10]+=(char)index; cJSON_AddNumberToObject(values,key,stackMin[index].load()); }
            char *json=cJSON_PrintUnformatted(batch);
            if(json) { confirmed=-1; inFlight=esp_mqtt_client_enqueue(client,"v1/devices/me/telemetry",json,0,1,0,true); cJSON_free(json); }
            Serial.printf("telemetry enqueue=%d pending=%u\n",inFlight,unsigned(history.count));
            cJSON_Delete(batch); lastSent=history.at(count-1).sample.uptime; sentAt=millis();
        }
        xEventGroupSetBits(health,8);
    }
}