# MQTT Migration Plan: sMQTTBroker to PicoMQTT

## Analysis Summary

### Current Implementation (sMQTTBroker)
- Uses `sMQTTBroker` library which implements an MQTT broker on the ESP8266
- The current `MQTTRelayClient` class inherits from `sMQTTBrokerWithoutEvent`
- Implements both broker and client functionality
- Uses custom event-based architecture with callbacks
- Complex implementation with many features not needed for this use case

### Target Implementation (PicoMQTT)
- PicoMQTT is already included in `platformio.ini`
- Lightweight MQTT client library specifically designed for ESP8266/ESP32
- Simpler API with direct subscription callbacks
- Better integration with ArduinoJson for JSON payload handling
- More efficient for client-only use cases

## Migration Plan

### Phase 1: Remove Existing sMQTTBroker Implementation

**Files to Remove/Modify:**
- `include/mqtt_relay_client.h` - Current MQTT client implementation
- `src/mqtt_relay_client.cpp` - Current MQTT client implementation
- Remove sMQTTBroker dependency from platformio.ini

**Code to Remove:**
- `MQTTRelayClient` class and all its methods
- sMQTTBroker-related includes and dependencies
- Complex event handling system

### Phase 2: Implement New PicoMQTT Client

**New Files to Create:**
- `include/pico_mqtt_relay_client.h` - New PicoMQTT-based client header
- `src/pico_mqtt_relay_client.cpp` - New PicoMQTT-based client implementation

**Key Implementation Details:**

1. **Header File Structure:**
```cpp
#include <PicoMQTT.h>
#include <ArduinoJson.h>
#include <ESP8266WiFi.h>
#include "relay_command.h"
#include "mqtt_config.h"

class PicoMqttRelayClient {
private:
    PicoMQTT::Client mqttClient;
    bool isConnected;
    String brokerIp;
    uint16_t brokerPort;
    String clientId;
    String username;
    String password;
    
    // Relay state tracking
    bool relayStates[MAX_RELAYS];
    unsigned long relayEndTimes[MAX_RELAYS];
    
    // Callback function
    typedef void (*RelayCommandCallback)(uint8_t relayIndex, uint32_t durationMs, uint8_t command);
    RelayCommandCallback commandCallback;
    
public:
    PicoMqttRelayClient();
    bool initialize(const String& brokerIp, uint16_t brokerPort, 
                   const String& clientId, const String& username, 
                   const String& password);
    void update();
    bool isConnectedToBroker() const;
    void setCommandCallback(RelayCommandCallback callback);
    void publishRelayStatus(uint8_t relayIndex, bool state);
    void checkRelayTimers();
    void setRelayState(uint8_t relayIndex, bool state);
    bool getRelayState(uint8_t relayIndex) const;
};
```

2. **Implementation Key Points:**
- Use PicoMQTT's simple subscription API
- Implement JSON parsing using ArduinoJson with Stream interface
- Maintain same relay state tracking and timer functionality
- Preserve existing callback mechanism for compatibility

3. **MQTT Subscription Setup:**
```cpp
mqttClient.subscribe(MQTT_TOPIC_RELAYS_CONTROL, [this](const char * topic, Stream & stream) {
    Serial.printf("Received relay command in topic '%s':\n", topic);
    
    // Parse JSON payload using Stream interface
    JsonDocument json;
    if (deserializeJson(json, stream)) {
        Serial.println("Failed to parse JSON payload.");
        return;
    }
    
    // Extract and handle relay command
    uint8_t relayIndex = json["relay_index"];
    uint32_t durationMs = json["duration_ms"];
    uint8_t command = json["command"];
    
    if (commandCallback) {
        commandCallback(relayIndex, durationMs, command);
    }
});
```

### Phase 3: Update Main Application

**Files to Modify:**
- `src/main.cpp` - Update to use new PicoMqttRelayClient
- `include/mqtt_config.h` - Keep existing configuration (compatible)
- `include/relay_command.h` - Keep existing relay command definitions

**Changes Required:**
- Replace `MQTTRelayClient` with `PicoMqttRelayClient`
- Update initialization and usage patterns
- Ensure relay command handling remains the same

### Phase 4: Testing and Validation

**Test Cases:**
1. WiFi connection and MQTT broker connection
2. Subscription to relay control topic
3. JSON payload parsing and command extraction
4. Relay state management and timing
5. Status publishing functionality
6. Error handling and reconnection

**Validation Criteria:**
- All existing functionality preserved
- Improved performance and memory usage
- Simpler codebase with better maintainability
- Compatible with existing ESP32 broker configuration

## Expected Benefits

1. **Simplified Architecture:**
   - Remove complex broker functionality not needed for client-only use
   - Cleaner, more focused codebase

2. **Better Performance:**
   - PicoMQTT is optimized for ESP8266
   - Reduced memory footprint
   - More efficient MQTT protocol handling

3. **Improved Maintainability:**
   - Standard MQTT client pattern
   - Better documentation and examples
   - Active community support

4. **Enhanced Reliability:**
   - Proven library with widespread adoption
   - Better error handling and recovery
   - Stream-based JSON parsing for efficiency

## Risk Assessment

**Low Risk:**
- PicoMQTT is already included and tested in the project
- Existing configuration and relay logic can be preserved
- Gradual migration approach possible

**Mitigation Strategies:**
- Implement comprehensive unit tests
- Maintain backward compatibility in API
- Preserve existing configuration structure
- Implement thorough error handling

## Timeline

1. **Day 1:** Remove sMQTTBroker, implement basic PicoMQTT client
2. **Day 2:** Implement relay command handling and state management
3. **Day 3:** Update main application and integrate
4. **Day 4:** Testing and validation
5. **Day 5:** Performance optimization and documentation

## Success Criteria

- ✅ All existing relay control functionality working
- ✅ MQTT connection stable and reliable
- ✅ JSON command parsing working correctly
- ✅ Memory usage reduced by at least 30%
- ✅ Code complexity significantly reduced
- ✅ Full compatibility with ESP32 broker configuration