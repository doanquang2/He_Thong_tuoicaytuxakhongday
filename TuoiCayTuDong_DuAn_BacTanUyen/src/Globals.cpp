#include "Globals.h"

SemaphoreHandle_t xLoRaMutex;

bool dangChayAuto = false;
int currentSlave = 0;
String incomingMessage = "";
bool newMsgAvailable = false;
int lastRssi = 0;

String gioLan1 = "06:30";
String gioLan2 = "17:15";
