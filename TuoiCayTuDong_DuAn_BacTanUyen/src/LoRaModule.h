#ifndef LORA_MODULE_H
#define LORA_MODULE_H

#include <Arduino.h>

void setupLoRa();
void sendLoRaCommand(String cmd);
void loRaTask(void *pvParameters); // Task nhận dữ liệu liên tục

#endif
