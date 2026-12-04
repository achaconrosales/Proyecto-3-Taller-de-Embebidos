#include "node.h"
#include "control.h"
#include "dht22.h"
#include "settings.h"
#include <driver/gpio.h>
#include <esp_task_wdt.h>

QueueHandle_t telemetry, backup, latest, commands, replies;
SemaphoreHandle_t stateMutex;
EventGroupHandle_t network, health;
TaskHandle_t tasks[5];
State state{false,false,false,true,8};
std::atomic_uint losses{0}, pending{0}, stackMin[5]{};
static SemaphoreHandle_t tiltEvents;
static std::atomic_uint tiltOpenings{0};
static bool dhtReady;
static constexpr int relayPin = 26;
static void IRAM_ATTR tiltEdge() {
    if (gpio_get_level(GPIO_NUM_27)) {
        tiltOpenings.fetch_add(1, std::memory_order_relaxed);
        return;
    }
    static uint32_t previous;
    uint32_t now = micros();
    if (now - previous < 75000) return;
    previous = now;
    BaseType_t wake = pdFALSE;
    xSemaphoreGiveFromISR(tiltEvents, &wake);
    if (wake) portYIELD_FROM_ISR();
}

static void sampling(void *) {
    esp_task_wdt_add(nullptr);
    TickType_t release = xTaskGetTickCount();
    int64_t previous = 0, lastDht = -1000000, opened = 0;
    Sample sample{};
    unsigned cycle = 0;
    uint32_t peakJitter = 0, peakExecution = 0;
    float window[3]{}, sum = 0;
    unsigned entries = 0, slot = 0;
    for (;;) {
        int64_t now = esp_timer_get_time();
        sample.jitter = previous ? llabs(now - previous - 500000) : 0;
        previous = now;
        sample.uptime = now / 1000;
        if (now >= 2000000 && now - lastDht >= 2000000) {
            lastDht = now;
            float temperature = 0, humidity = 0;
            sample.valid = dhtReady && readDht(temperature, humidity);
            if (sample.valid) {
                sum += temperature - window[slot]; window[slot] = temperature;
                slot = (slot + 1) % 3; if (entries < 3) ++entries;
                sample.temp = sum / entries; sample.hum = humidity;
            } else { memset(window, 0, sizeof(window)); sum = 0; entries = slot = 0; }
        }
        sample.light = analogRead(34);
        if (!sample.door && sample.light >= 2200) { sample.door = true; opened = now; }
        if (sample.light <= 1800) sample.door = false;
        sample.seconds = sample.door ? (now - opened) / 1000000 : 0;
        while (xSemaphoreTake(tiltEvents, 0)) ++sample.tilts;
        digitalWrite(17, cycle % 2);
        sample.execution = esp_timer_get_time() - now;
        peakJitter = std::max(peakJitter, sample.jitter);
        peakExecution = std::max(peakExecution, sample.execution);
        xQueueOverwrite(latest, &sample);
        if (++cycle % 4 == 0) {
            Record record{sample,{}};
            record.sample.jitter = peakJitter; record.sample.execution = peakExecution;
            peakJitter = peakExecution = 0;
            xSemaphoreTake(stateMutex, portMAX_DELAY); record.state = state; xSemaphoreGive(stateMutex);
            if (!xQueueSend(telemetry, &record, 0)) {
                Record discarded;
                if (xQueueReceive(telemetry, &discarded, 0)) ++losses;
                if (!xQueueSend(telemetry, &record, 0)) ++losses;
            }
        }
        xEventGroupSetBits(health, 1); esp_task_wdt_reset();
        vTaskDelayUntil(&release, pdMS_TO_TICKS(500));
    }
}

static void control(void *) {
    esp_task_wdt_add(nullptr);
    State local = state;
    Sample sample{};
    bool muted = false, previousMute = false, previousMode = false;
    unsigned previousCauses = 0;
    uint32_t mismatch = 0;
    TiltTimer tiltTimer;
    for (;;) {
        Command command{};
        bool received = xQueueReceive(commands, &command, pdMS_TO_TICKS(50));
        xQueuePeek(latest, &sample, 0);
        bool mute = !digitalRead(32), mode = !digitalRead(33);
        if (mode && !previousMode) local.manual = !local.manual;
        previousMode = mode;
        if (received && command.action == SetHigh) local.high = command.value;
        if (received && command.action == SetRelay) { local.manual = true; local.relay = command.value != 0; }
        if (!local.manual) local.relay = thermostat(local.relay, sample.valid, sample.temp, local.high);
        bool level = RELAY_ACTIVE_LOW ? !local.relay : local.relay;
        if (digitalRead(relayPin) != level) { digitalWrite(relayPin, level); vTaskDelay(pdMS_TO_TICKS(30)); }
        local.feedback = digitalRead(25);
        if (local.relay == local.feedback) mismatch = millis();
        unsigned openings = tiltOpenings.load(std::memory_order_relaxed);
        bool tilted = tiltTimer.update(!digitalRead(27), openings, millis());
        unsigned causes = (!sample.valid) | ((sample.valid && sample.temp > local.high) << 1) |
            ((sample.valid && sample.temp < 2) << 2) | ((sample.seconds >= 10) << 3) |
            ((millis() - mismatch >= 3000) << 4) | (tilted << 5);
        if (!causes || (causes & ~previousCauses)) muted = false;
        local.alarm = causes != 0;
        if (local.alarm && ((mute && !previousMute) || (received && command.action == Silence))) muted = true;
        previousMute = mute;
        bool buzzing = local.alarm && !muted;
        if (causes != previousCauses || bool(digitalRead(13)) != buzzing)
            Serial.printf("alarm t=%lu causes=%x tilt=%u buzzer=%u\n", millis(), causes, tilted, buzzing);
        previousCauses = causes;
        digitalWrite(4, local.alarm); digitalWrite(13, buzzing);
        xSemaphoreTake(stateMutex, portMAX_DELAY); state = local; xSemaphoreGive(stateMutex);
        if (received && command.id[0]) {
            Reply reply{}; strlcpy(reply.id, command.id, sizeof(reply.id));
            if (command.action == SetHigh) snprintf(reply.json, sizeof(reply.json), "%.2f", local.high);
            else strlcpy(reply.json, command.action == Invalid ? "{\"error\":\"invalid request\"}" :
                (command.action == Silence || local.feedback ? "true" : "false"), sizeof(reply.json));
            if (!xQueueSend(replies, &reply, 0)) ++losses;
        }
        xEventGroupSetBits(health, 2); esp_task_wdt_reset();
    }
}

static void supervisor(void *) {
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(1000));
        auto beats = xEventGroupClearBits(health, 15);
        for (unsigned index = 0; index < 5; ++index) stackMin[index] = uxTaskGetStackHighWaterMark(tasks[index]);
        Sample sample{}; xQueuePeek(latest, &sample, 0);
        State snapshot; xSemaphoreTake(stateMutex,portMAX_DELAY); snapshot=state; xSemaphoreGive(stateMutex);
        Serial.printf("t=%llu dht=%s relay=%u fb=%u alarm=%u jitter_us=%u exec_us=%u heartbeat=%x pending=%u lost=%u heap_min=%u\n",
            (unsigned long long)sample.uptime, sample.valid ? "ok" : "invalid", snapshot.relay, snapshot.feedback, snapshot.alarm,
            unsigned(sample.jitter),unsigned(sample.execution),unsigned(beats & 15),pending.load(),losses.load(),unsigned(ESP.getMinFreeHeap()));
    }
}

void setup() {
    Serial.begin(115200);
    gpio_set_level(GPIO_NUM_26, RELAY_ACTIVE_LOW); pinMode(relayPin, OUTPUT); digitalWrite(relayPin, RELAY_ACTIVE_LOW);
    for (int pin : {4,13,16,17}) pinMode(pin, OUTPUT);
    for (int pin : {27,32,33}) pinMode(pin, INPUT_PULLUP);
    pinMode(25, INPUT_PULLDOWN); pinMode(34, INPUT);
    telemetry=xQueueCreate(20,sizeof(Record)); backup=xQueueCreate(20,sizeof(Record)); latest=xQueueCreate(1,sizeof(Sample));
    commands=xQueueCreate(10,sizeof(Command)); replies=xQueueCreate(10,sizeof(Reply)); stateMutex=xSemaphoreCreateMutex();
    network=xEventGroupCreate(); health=xEventGroupCreate(); tiltEvents=xSemaphoreCreateCounting(255,0);
    configASSERT(telemetry && backup && latest && commands && replies && stateMutex && network && health && tiltEvents);
    dhtReady=beginDht(); attachInterrupt(27,tiltEdge,CHANGE);
    esp_task_wdt_config_t watchdog{5000,0,true};
    if (esp_task_wdt_status(nullptr)==ESP_ERR_INVALID_STATE) ESP_ERROR_CHECK(esp_task_wdt_init(&watchdog));
    else ESP_ERROR_CHECK(esp_task_wdt_reconfigure(&watchdog));
    auto spawn=[](TaskFunction_t fn,const char *name,int stack,int priority,int index,int core){
        if(xTaskCreatePinnedToCore(fn,name,stack,nullptr,priority,&tasks[index],core)!=pdPASS) abort();
    };
    spawn(sampling,"A",4096,10,0,1); spawn(control,"B",4096,8,1,1); spawn(communications,"C",6144,5,2,0);
    spawn(storage,"E",6144,4,4,0); spawn(supervisor,"D",3072,3,3,1);
}
void loop() { vTaskDelay(pdMS_TO_TICKS(1000)); }