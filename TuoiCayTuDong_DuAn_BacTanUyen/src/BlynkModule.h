#ifndef BLYNK_MODULE_H
#define BLYNK_MODULE_H

#include <Arduino.h>

void setupBlynk();
void blynkTask(void *pvParameters); // Task chạy Blynk.run()
bool isTimeForAuto(); // Kiểm tra có đúng giờ chạy không (cho phép trễ 5p)

// Các hàm wrapper để tránh include thư viện Blynk ở file khác
void blynkWrite(int pin, int val);
void blynkWrite(int pin, String val);
void blynkLogEvent(String event, String msg);
void sendTelegramMessage(String msg); // Hàm gửi Telegram công khai

#endif
