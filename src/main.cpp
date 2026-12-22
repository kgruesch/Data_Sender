#include <Arduino.h>

// #include <vector>
#include <WiFi.h>
#include <esp_wifi.h>
#include <esp_now.h>
// #include <stdlib.h>
#include <ADS1115_lite.h>
#include <Wire.h>
#include <driver/gpio.h>

// Globals

int peerStatus = 0;
uint8_t broadcastAddr[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};


ADS1115_lite ADS(ADS1115_DEFAULT_ADDRESS);

typedef struct struct_message {
  float boost_volts, boost_mBar, IAT_volts, Oil_pres_kPa, aux_volts;
} struct_message; 

struct_message msg;

float read_ADS(int channel) {
  switch (channel) {
    case 0: ADS.setMux(ADS1115_REG_CONFIG_MUX_SINGLE_0); break;
    case 1: ADS.setMux(ADS1115_REG_CONFIG_MUX_SINGLE_1); break;
    case 2: ADS.setMux(ADS1115_REG_CONFIG_MUX_SINGLE_2); break;
    case 3: ADS.setMux(ADS1115_REG_CONFIG_MUX_SINGLE_3); break;
  }
  ADS.triggerConversion();
  delayMicroseconds(1500);
  int16_t Raw = ADS.getConversion();
  // Serial.print("Raw: "); Serial.println(Raw);
  return (6.144 * Raw / 32767);
}

void OnDataSent(const uint8_t *mac_addr, esp_now_send_status_t status) {
  Serial.print("Send Status: ");
  Serial.println(status == ESP_NOW_SEND_SUCCESS ? "Success   " : "Fail   ");
  status == ESP_NOW_SEND_SUCCESS ? neopixelWrite(21, 0, 0, 45) : neopixelWrite(21, 45, 0, 0); 
  status == ESP_NOW_SEND_SUCCESS ? peerStatus = 1 : peerStatus = 0;
}


void scanI2C() {
  Serial.println("Scanning I2C...");
  for (uint8_t addr = 1; addr < 127; addr++) {
    Wire.beginTransmission(addr);
    if (Wire.endTransmission() == 0) {
      Serial.print("Found 0x"); Serial.println(addr, HEX);
    }
  }
}

void setup() {
  pinMode(5, OUTPUT);
  digitalWrite(5, LOW);
  Serial.begin(115200);
  Serial.println("Serial on");
  WiFi.mode(WIFI_STA);
  esp_wifi_set_promiscuous(true);
  esp_wifi_set_channel(1, WIFI_SECOND_CHAN_NONE);
  esp_wifi_set_promiscuous(false);
  WiFi.disconnect();
  WiFi.setTxPower(WIFI_POWER_MINUS_1dBm);
  delay(200);
  Serial.println("Wifi on");
  Wire.begin(/*SDA=*/7, /*SCL=*/6, 100000);  // <-- swapped here

  if (esp_now_init() != ESP_OK) {
    Serial.println("Error initializing ESP-NOW");
    return;
  }
  else {
    Serial.println("ESP-NOW initialized");
  }

  esp_now_register_send_cb(OnDataSent);
  pinMode(5, OUTPUT_OPEN_DRAIN);
  digitalWrite(5, HIGH);
  esp_now_peer_info_t broadcastPeer = {};
  memcpy(broadcastPeer.peer_addr, broadcastAddr, 6);
  broadcastPeer.channel = 0;
  broadcastPeer.encrypt = false;

if (!esp_now_is_peer_exist(broadcastPeer.peer_addr)) {
  esp_now_add_peer(&broadcastPeer);
}
  
  scanI2C(); 
  
  ADS.setGain(ADS1115_REG_CONFIG_PGA_6_144V);
  ADS.setSampleRate(ADS1115_REG_CONFIG_DR_860SPS);
  if (!ADS.testConnection()) {
    Serial.println("ADS1115 Connection failed");
    return;
  }
  else {
    Serial.println("ADS1115 Connection successful");
    neopixelWrite(10, 0, 45, 0);
    delay(1000);
    neopixelWrite(10, 0, 0, 0); 
  }
  
}

void loop() {
  msg.boost_volts  = read_ADS(0);
  delay(10);
  msg.boost_mBar   = msg.boost_volts * 541.1765f - 16.4706f;
  delay(10);
  msg.IAT_volts    = read_ADS(1);
  delay(10);
  msg.Oil_pres_kPa = read_ADS(2) * 243.9 - 71.94;
  delay(10);
  msg.aux_volts    = read_ADS(3) * 450 - 255;
  delay(10);

  esp_now_send(broadcastAddr, (uint8_t*)&msg, sizeof(msg));
  delay(30); // real interval now

  neopixelWrite(21, 0, 45, 0); // optional: solid = alive, doesn't mean anyone's listening
  if (!ADS.testConnection()) neopixelWrite(21, 45, 0, 0);
}
  

