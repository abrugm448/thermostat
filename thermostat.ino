#include <MyWifi.h>
#include <WiFi.h>
#include <ArduinoHA.h>

#include "Secrets.h"
// #pragma once
// #include <Arduino.h>
// const IPAddress brokerAddr(192, 168, 2, 51);
// constexpr char MQTT_USER[] = "***";
// constexpr char MQTT_PASSWORD[] = "****";


MyWifi wifi;
WiFiClient client;
HADevice device;
HAMqtt mqtt(client, device, 12);
HASensorNumber co2Sensor("co2", HASensorNumber::PrecisionP0);

int co2 = -1;

// 5V Relay Module
// add cable to com (middle) and NO (normally open), this will give current if the relay is on/high
const int RELAY_PIN = 4;
HABinarySensor thermostatStatus("thermostat_status");
HAButton thermostatOn("thermostat_on");
HAButton thermostatOff("thermostat_off");

int readCO2()
{
  const uint8_t cmd[4] = { 0x11, 0x01, 0x01, 0xED };
  uint8_t buf[8];

  while (Serial2.available())
  {
    Serial2.read();
  }

  Serial2.write(cmd, 4);
  delay(200);

  if (Serial2.available() < 8)
  {
    return -1;
  }

  Serial2.readBytes(buf, 8);

  if (buf[0] != 0x16)
  {
    return -1;
  }

  return buf[3] * 256 + buf[4];
}

void thermostatOnTriggered(HAButton* button)
{
  digitalWrite(RELAY_PIN, HIGH);
  thermostatStatus.setState(true); 
  Serial.println("Thermostat on triggered");
}

void thermostatOffTriggered(HAButton* button)
{
  digitalWrite(RELAY_PIN, LOW);
  thermostatStatus.setState(false); 
  Serial.println("Thermostat off triggered");
}

void setupHa()
{
  // Unique device idbased on MAC+
  byte mac[6];
  WiFi.macAddress(mac);

  //
  // device info shown in home assistant
  device.setUniqueId(mac, sizeof(mac));
  device.setName("Thermostat");
  device.setSoftwareVersion("1.0.0");
  device.setManufacturer("Zelfbouw");

  //
  // show online state in ha
  device.enableSharedAvailability();
  device.enableLastWill();

  //
  // co2 sensor
  co2Sensor.setName("CO2");
  co2Sensor.setDeviceClass("carbon_dioxide");
  co2Sensor.setStateClass("measurement");
  co2Sensor.setUnitOfMeasurement("ppm");

  //
  // thermostat
  thermostatStatus.setName("Thermostat");
  thermostatStatus.setDeviceClass("running");
  thermostatStatus.setIcon("mdi:thermostat");

  thermostatOn.setName("Thermostat on");
  thermostatOn.setIcon("mdi:thermostat");
  thermostatOn.onCommand(thermostatOnTriggered);

  thermostatOff.setName("Thermostat off");
  thermostatOff.setIcon("mdi:thermostat");
  thermostatOff.onCommand(thermostatOffTriggered);

  //
  // connect to Mosquitto
  mqtt.begin(brokerAddr, MQTT_USER, MQTT_PASSWORD);
}

void handleRoot()
{
}


void setup()
{
  Serial.begin(115200);
  delay(1000);
  Serial.printf("Reset reason: %d\n", esp_reset_reason());

  Serial2.begin(9600, SERIAL_8N1, 16, 17);  // RX=16, TX=17

  pinMode(RELAY_PIN, OUTPUT);  // activate relais pin

  uint8_t mac[6] = { 0x02, 0x12, 0x34, 0x56, 0x78, 0x9A };  // needs to be unique on each new esp32 device
  wifi.connect(mac);
  setupHa();
}

void loop()
{
  mqtt.loop();  //keep looping

  static unsigned long last = 0;
  if (millis() - last > 10000)
  {
    last = millis();

    //
    // co2
    co2 = readCO2();
    Serial.println(co2);

    if (co2 > 0)
    {
      co2Sensor.setValue((int32_t)co2);
    }

    //
    // relay status
    thermostatStatus.setState(digitalRead(RELAY_PIN) == HIGH);
  }

  //
  // catch mqtt connection lost
  static unsigned long lastOk = 0;
  if (mqtt.isConnected())
  {
    lastOk = millis();
  }
  else if (millis() - lastOk > 300000)
  {
    Serial.println("MQTT connection lost, restarting...");
    ESP.restart();
  }

  delay(100);
}