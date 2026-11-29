#pragma once
#if __has_include("secrets.h")
#include "secrets.h"
#endif
#ifndef WIFI_SSID
#define WIFI_SSID ""
#define WIFI_PASSWORD ""
#define TB_TOKEN ""
#endif
#ifndef TB_HOST
#define TB_HOST "mqtt.thingsboard.cloud"
#endif
#ifndef RELAY_ACTIVE_LOW
#define RELAY_ACTIVE_LOW 1
#endif