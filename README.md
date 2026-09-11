### documentation for mqtt client
## 1. Setup
# WiFi connection

The client connects to the router with parameters specified in secrets.h each user must provide their own wifi ssid and password in /include/secrets.h the template is in /include/secrets.h.example
MQTT topics

# {mac-address} - the esp's address
# devices/{mac-addres}/changeDevicePin
this topic can recieve such json messages: payload -> {"devicePin": int}
if this payload is processed the esp's output pin is going to be changed to the provided integer

# devices/{mac-addres}/enableDevice
this topic can recieve such json messages: payload -> {"duration": uint32_t}

if payload is correct the device should change its devicePin state to HIGH for the duration provided in the uint32_t in milliseconds if the timer runs out the device should change its devicePin to LOW
# devices/{mac-addres}/disableDevice - emergency stop

if any message is sent there it will flip the devicePin to LOW payload -> any
# devices/{mac-addres}/changeDeviceTypeId

payload -> {"deviceTypeid": int} changes the variable deviceTypeId to specified number
# devices/report/{mac-address}

publishes JSON of the sensor's current state { "devicePin": int, "isRunning": bool, "durationLeft": uint32_t, "pinState": devicePinState }
## 2. METHODS
# uint32_t changePinState(uint32_t state, uint32_t pin)
changes the designated devicePin accorgingly to the state variable
if state == 1 then HIGH if state == 0 then LOW

# void startTimer(uint32_t dur)
starts the timer

# void stopTimer()
stops the timer

# void report(const char topic[], const JsonDocument doc)
serializes provided json to the mqttPayload char and publishes to "devices/report/{mac-address}"

{
        "devicePin": devicePin;
        "isRunning": isRunning;
        "durationLeft": durationLeft; 
        "pinState": devicePinState;
}

# uint32_t getUint32FromJson(JsonVariant v, uint32_t defaultValue = 0)
gets the value from JsonDocument
