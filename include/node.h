#pragma once
#include <Arduino.h>
#include <atomic>

struct Sample {
    int64_t uptime;
    float temp, hum;
    uint32_t light, seconds, tilts, jitter, execution;
    bool valid, door;
};
struct State { bool manual, relay, feedback, alarm; float high; };
struct Record { Sample sample; State state; };
enum Action { SetRelay, GetRelay, SetHigh, Silence, ToggleMode, Invalid };
struct Command { Action action; float value; char id[20]; };
struct Reply { char id[20], json[48]; };
extern QueueHandle_t telemetry, backup, latest, commands, replies;
extern SemaphoreHandle_t stateMutex;
extern EventGroupHandle_t network, health;
extern TaskHandle_t tasks[5];
extern State state;
extern std::atomic_uint losses, pending;
extern std::atomic_uint stackMin[5];
void communications(void *);
void storage(void *);