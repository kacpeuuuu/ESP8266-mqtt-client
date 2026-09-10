#include <Arduino.h>
#include <PicoMQTT.h>
#include <ESP8266WiFi.h>
#include <ArduinoJson.h>
#include "secrets.h"

PicoMQTT::Client mqtt(BROKER_ADDRESS, BROKER_PORT);


// uint32_t deviceIdentifier = 0; // mac address is the device unique id 
uint32_t deviceTypeId = 1;
uint32_t devicePin = 5;
uint32_t devicePinState = 0;
uint8_t mac[6];


//TIMER
uint32_t eventStartTime = 0;
uint32_t duration = 0;
uint32_t durationLeft = 0;
bool isRunning = false;

static char topicChangeDevicePin[64];
static char topicEnableDevice[64];
static char topicDisableDevice[64];
static char topicChangeDeviceTypeId[64];
// static char topicChangeDeviceIdentifier[64];

uint32_t changePinState(uint32_t state, uint32_t pin)
{
    pinMode(pin, OUTPUT);
    Serial.printf("Changing state of pin: '%d' to: '%d'\n", pin, state);
    if (state == 1)
    {
        digitalWrite(pin, HIGH);
        return 1;
    }
    else if (state == 0)
    {
        digitalWrite(pin, LOW);
        return 0;
    }
    return 100;
}


void startTimer(uint32_t dur)   
{
    isRunning = true;
    eventStartTime = millis();
    duration = dur;

    devicePinState = changePinState(1, devicePin);
    Serial.println("started timer");
}

void stopTimer()
{
    isRunning = false;
    duration = 0;
    durationLeft = 0;
    devicePinState = changePinState(0, devicePin);
    Serial.println("stopped timer");
}

void report(const char topic[], const JsonDocument doc)
{
    char mqqtPayload[128];
    serializeJson(doc, mqqtPayload);
    
    mqtt.publish(topic, mqqtPayload);
    // Serial.printf("Publishing message in topic '%s': %s\n", topic, mqqtPayload);
}

uint32_t getUint32FromJson(JsonVariant v, uint32_t defaultValue = 0)
{
    if (v.isNull())
    {
        return 0;
    }
    if (v.is<int>())
    {
        return v;
    }
    return defaultValue;
}



// for debugging
const char* getJsonType(JsonVariant v) {
    if (v.is<bool>())        return "boolean";
    if (v.is<int>())         return "integer";
    if (v.is<float>())       return "float";
    if (v.is<const char*>()) return "string";
    if (v.is<JsonObject>())  return "object";
    if (v.is<JsonArray>())   return "array";
    return "null/unknown";
}


void setup() {

    // WIFI SETTINGS
    Serial.begin(115200);
    WiFi.mode(WIFI_STA);
    WiFi.persistent(true);
    WiFi.setAutoReconnect(true);
    WiFi.config(local_IP, gateway, subnet, dns1);
    //WiFi.setPhyMode(WIFI_PHY_MODE_11G);
    WiFi.begin(SSID, PASSWORD, channel, bssid);
    Serial.println("PODLACZONO DO WIFI");

    while (WiFi.status() != WL_CONNECTED) {
        delay(50);
        Serial.print(".");
    }



    //SETUP TOPICS FOR MQTT
    WiFi.macAddress(mac);
                   // devices/{mac-address}/changeDevicePin
    snprintf(topicChangeDevicePin, sizeof(topicChangeDevicePin), "devices/%02X:%02X:%02X:%02X:%02X:%02X/changeDevicePin",
        mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
    mqtt.subscribe(topicChangeDevicePin, [](const char * topic, const char * payload){
        // payload -> {"devicePin": int} 
        JsonDocument doc;
        DeserializationError error = deserializeJson(doc, payload);
        // Serial.printf("Received message in topic '%s': %s\n", topic, payload);

        if (error) {
            Serial.println("ERROR during deserialization");
            Serial.println(error.c_str());
            return;
        } 

        if (!isRunning) {           // dont allow for changing the pin if the timer is running
            uint32_t tempDevicePin = getUint32FromJson(doc["devicePin"]);
            devicePin = tempDevicePin;
        }
    });


                   // devices/{mac-address}/enableDevice
    snprintf(topicEnableDevice, sizeof(topicEnableDevice), "devices/%02X:%02X:%02X:%02X:%02X:%02X/enableDevice",
        mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
    mqtt.subscribe(topicEnableDevice, [](const char * topic, const char * payload){
        // payload -> {"duration": uint32_t}
        JsonDocument doc;
        DeserializationError error = deserializeJson(doc, payload);
        // Serial.printf("Received message in topic '%s': %s\n", topic, payload);

        uint32_t tempDuration = 0;

        if (error) {
            Serial.println("ERROR during deserialization");
            Serial.println(error.c_str());
            return;
        } 
        
        tempDuration = getUint32FromJson(doc["duration"]);


        if (tempDuration >= 1000) // no shorter than 1s will be allowed
        {
            startTimer(tempDuration);
        }

        if (tempDuration == 0) // stops timer if is time is set to 0 / another way to stop the timer 
        {
            stopTimer();
        }
    });

    snprintf(topicDisableDevice, sizeof(topicDisableDevice), "devices/%02X:%02X:%02X:%02X:%02X:%02X/disableDevice",
        mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
    mqtt.subscribe(topicDisableDevice, [](const char * topic, const char * payload){
        // payload -> {"duration": uint32_t}

        // Serial.printf("Received message in topic '%s': %s\n", topic, payload);
        devicePinState = changePinState(0, devicePin);
        stopTimer();
        Serial.printf("DEVICE DISABLED PIN: '%d'", devicePin);
    });

               // devices/{mac-address}/changeDeviceTypeId
    snprintf(topicChangeDeviceTypeId, sizeof(topicChangeDeviceTypeId), "devices/%02X:%02X:%02X:%02X:%02X:%02X/changeDeviceTypeId",
        mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);

    mqtt.subscribe(topicChangeDeviceTypeId, [](const char * topic, const char * payload){
        // payload -> {"deviceTypeId": int}
        Serial.printf("Received message in topic '%s': %s\n", topic, payload);
        
        JsonDocument doc;
        DeserializationError error = deserializeJson(doc, payload);

        if (error) {
            Serial.println("ERROR during deserialization");
            Serial.println(error.c_str());
            return;
        } 

        Serial.println("Deserialized succesfully");
        if (doc["deviceTypeId"].isNull())
        {
            deviceTypeId = 0;
            Serial.println("NULL!");
        }
        if (doc["deviceTypeId"].is<int>())
        {
            deviceTypeId = doc["deviceTypeId"];
            Serial.printf("changed devicetypeID to %d", deviceTypeId);

        }    
    });


    //        // devices/{mac-address}/changeDeviceIdentifier
    // snprintf(topicChangeDeviceIdentifier, sizeof(topicChangeDeviceIdentifier), "devices/%02X:%02X:%02X:%02X:%02X:%02X/changeDeviceIdentifier",
    //     mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);

    // mqtt.subscribe(topicChangeDeviceIdentifier, [](const char * topic, const char * payload) {
    //     // payload -> {"deviceIdentifier" : int}
    //     Serial.printf("Received message in topic '%s': %s\n", topic, payload);
    // });



    //SUBSCRIBE TO devices/report topic
    mqtt.subscribe("devices/report", [](const char * topic, const char * payload) {
        // Serial.printf("Received message in topic '%s': %s\n", topic, payload);
        // setting up json and the topic for reporting to the broker 
        char reportTopic[64];

        snprintf(reportTopic, sizeof(reportTopic), "devices/report/%02X:%02X:%02X:%02X:%02X:%02X", 
             mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);

        // Serial.println(reportTopic);

        JsonDocument doc;
        // doc["deviceIdentifier"] = deviceIdentifier;
        // doc["deviceTypeId"] = deviceTypeId;
        doc["devicePin"] = devicePin;
        doc["isRunning"] = isRunning;
        doc["durationLeft"] = durationLeft; 
        doc["pinState"] = devicePinState;
        // Serial.printf(reportTopic);
        report(reportTopic, doc);
    });




    mqtt.connected_callback = [] {
        Serial.println("PicoMQTT reports: Connected successfully!");
    };

    mqtt.disconnected_callback = [] {
        Serial.println("PicoMQTT reports: Disconnected!");
    };

    mqtt.begin();
    Serial.println("STARTED");
    delay(250);
}



void loop() {
    mqtt.loop();

    if(isRunning) {
        uint32_t currentMillis = millis();
        uint32_t elapsed = currentMillis - eventStartTime;
        if(elapsed >= duration)
        {
            stopTimer();
            Serial.println("ended the loop");

        }
        else {
            durationLeft = duration - elapsed;
        }
        // Serial.println(durationLeft);
    }
    
    yield();
    // Serial.println(devicePin);
    // Serial.println(digitalRead(devicePin));
}
