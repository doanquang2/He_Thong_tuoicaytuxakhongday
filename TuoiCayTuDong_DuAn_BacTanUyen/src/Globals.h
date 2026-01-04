#ifndef GLOBALS_H
#define GLOBALS_H

#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

// Mutex để tránh xung đột khi 2 task cùng dùng LoRa
extern SemaphoreHandle_t xLoRaMutex;

// Biến trạng thái hệ thống
extern bool dangChayAuto;
extern int currentSlave;
extern String incomingMessage; // Tin nhắn LoRa mới nhận
extern bool newMsgAvailable;   // Cờ báo có tin nhắn mới
extern int lastRssi;           // Lưu cường độ tín hiệu gói tin cuối cùng

// Cấu hình giờ
extern String gioLan1;
extern String gioLan2;

#endif
