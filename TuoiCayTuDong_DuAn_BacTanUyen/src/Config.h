#ifndef CONFIG_H
#define CONFIG_H

#include <Arduino.h>

// === BLYNK CONFIG ===
#define BLYNK_TEMPLATE_ID "TMPL64Z6Gutwn"
#define BLYNK_TEMPLATE_NAME "TUOICAYTUDONG"
#define BLYNK_AUTH_TOKEN    "8UkFhOeuSz76lcMWjAY2maTmvpVLgAYv"

// === WIFI CONFIG ===
#define WIFI_SSID "THU UYEN"
#define WIFI_PASS "03032002"

// === PIN CONFIG ===
#define LORA_NSS        5
#define LORA_RST       14
#define LORA_DIO0       2
#define LORA_FREQ    433E6

#define RELAY_CAP_NGUON  2   // Bơm chính
#define RELAY_PHU        4   // Bơm phụ / tăng áp

#define WDT_TIMEOUT      30  // Thời gian chờ Watchdog (giây)

// === TELEGRAM CONFIG ===
#define TELEGRAM_BOT_TOKEN "8453858749:AAEUCFyWXKT2TaGTfZZlnVSbQ9a91yjqXkc" 
#define TELEGRAM_CHAT_ID   "-5000682978"                                      

#endif
