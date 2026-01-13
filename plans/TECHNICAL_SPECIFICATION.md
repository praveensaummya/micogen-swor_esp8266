# Technical Specification: PicoMQTT Relay Client Implementation

## System Architecture

### Current Architecture (sMQTTBroker)
```mermaid
graph TD
    A[ESP8266 Relay Client] -->|sMQTTBroker| B[MQTT Broker Functionality]
    A -->|sMQTTClient| C[MQTT Client Functionality]
    A -->|Complex Event System| D[Event Callbacks]
    B -->|Handles Connections| E[TCP Server]
    C -->|Handles Subscriptions| F[Topic Management]
```

### Target Architecture (PicoMQTT)
```mermaid
graph TD
    A[ESP8266 Relay Client] -->|PicoMQTT::Client| B[MQTT Client]
    B -->|Simple API| C[Direct Callbacks]
    B -->|Efficient| D[Stream-based Processing]
    A -->|ArduinoJson| E[JSON Parsing]
    E -->|Stream Interface| B
```

## Detailed Component Design

### 1. PicoMqttRelayClient Class

**Responsibilities:**
- Manage MQTT connection to ESP32 broker
- Subscribe to relay control topics
- Parse and process relay commands
- Maintain relay state and timers
- Publish relay status updates

**Public Interface:**

```cpp
class PicoMqttRelayClient {
public:
    // Construction and Initialization
    PicoMqttRelayClient();
    bool initialize(const String& brokerIp, uint16_t brokerPort, 
                   const String& clientId, const String& username, 
                   const String& password);
    
    // Main Update Loop
    void update();
    
    // Connection Management
    bool isConnectedToBroker() const;
    String getConnectionStatus() const;
    
    // Relay Command Handling
    void setCommandCallback(RelayCommandCallback callback);
    
    // Relay State Management
    void setRelayState(uint8_t relayIndex, bool state);
    bool getRelayState(uint8_t relayIndex) const;
    void checkRelayTimers();
    
    // Status Publishing
    void publishRelayStatus(uint8_t relayIndex, bool state);
    void publishSystemStatus();
};
```

### 2. MQTT Message Flow

```mermaid
sequenceDiagram
    participant ESP8266 as ESP8266 Client
    participant ESP32 as ESP32 Broker
    participant Relay as Relay Hardware
    
    ESP8266->>ESP32: Connect to MQTT Broker
    ESP32-->>ESP8266: Connection Acknowledged
    
    ESP8266->>ESP32: Subscribe to "mushroom_farm/relays/control"
    ESP32-->>ESP8266: Subscription Confirmed
    
    loop Main Loop
        ESP32->>ESP8266: Publish JSON Command
        ESP8266->>ESP8266: Parse JSON with ArduinoJson
        ESP8266->>ESP8266: Validate Command
        ESP8266->>Relay: Execute Command
        ESP8266->>ESP32: Publish Status Update
    end
```

### 3. JSON Command Processing

**Command Format:**
```json
{
  "relay_index": 1,
  "duration_ms": 1000, 
  "command": 1
}
```

**Processing Flow:**
```mermaid
graph TD
    A[Receive MQTT Message] --> B[Stream to ArduinoJson]
    B --> C[Parse JSON Document]
    C -->|Success| D[Extract Fields]
    C -->|Failure| E[Log Error]
    D --> F[Validate Command]
    F -->|Valid| G[Execute Callback]
    F -->|Invalid| E[Log Error]
    G --> H[Update Relay State]
    H --> I[Start Timer if Pulse]
```

### 4. Relay State Management

**State Machine:**
```mermaid
stateDiagram-v2
    [*] --> Off
    Off --> On: CMD_ON
    On --> Off: CMD_OFF
    Off --> Pulsing: CMD_PULSE
    Pulsing --> Off: Timer Expired
    On --> Off: CMD_OFF (override)
    Pulsing --> Off: CMD_OFF (override)
```

### 5. Error Handling Strategy

```mermaid
graph TD
    A[MQTT Connection Lost] --> B[Attempt Reconnect]
    B -->|Success| C[Resume Normal Operation]
    B -->|Failure| D[Wait Reconnect Delay]
    D --> B
    
    E[JSON Parse Error] --> F[Log Error Details]
    F --> G[Continue Processing]
    
    H[Invalid Command] --> I[Log Validation Error]
    I --> G
    
    J[Relay Index Out of Range] --> K[Log Range Error]
    K --> G
```

## Implementation Details

### MQTT Client Initialization

```cpp
bool PicoMqttRelayClient::initialize(const String& brokerIp, uint16_t brokerPort,
                                   const String& clientId, const String& username,
                                   const String& password) {
    this->brokerIp = brokerIp;
    this->brokerPort = brokerPort;
    this->clientId = clientId;
    this->username = username;
    this->password = password;
    
    // Initialize relay states
    for (int i = 0; i < MAX_RELAYS; i++) {
        relayStates[i] = false;
        relayEndTimes[i] = 0;
    }
    
    // Initialize MQTT client
    mqttClient = PicoMQTT::Client(brokerIp.c_str(), brokerPort);
    
    // Set up subscription with callback
    mqttClient.subscribe(MQTT_TOPIC_RELAYS_CONTROL, 
        [this](const char * topic, Stream & stream) {
            handleRelayCommand(topic, stream);
        }
    );
    
    isConnected = false;
    return true;
}
```

### Main Update Loop

```cpp
void PicoMqttRelayClient::update() {
    // Handle MQTT client operations
    mqttClient.loop();
    
    // Check and manage connection state
    if (!isConnected && WiFi.status() == WL_CONNECTED) {
        attemptConnection();
    }
    
    // Check relay timers
    checkRelayTimers();
    
    // Periodic status updates
    if (millis() - lastStatusTime > MQTT_PUBLISH_INTERVAL) {
        publishSystemStatus();
        lastStatusTime = millis();
    }
}
```

### Relay Command Handling

```cpp
void PicoMqttRelayClient::handleRelayCommand(const char * topic, Stream & stream) {
    Serial.printf("Received relay command in topic '%s':\n", topic);
    
    // Parse JSON using Stream interface for efficiency
    JsonDocument json;
    DeserializationError error = deserializeJson(json, stream);
    
    if (error) {
        Serial.print("JSON parsing failed: ");
        Serial.println(error.c_str());
        return;
    }
    
    // Extract command fields
    uint8_t relayIndex = json["relay_index"];
    uint32_t durationMs = json["duration_ms"];
    uint8_t command = json["command"];
    
    Serial.printf("Command: index=%u, duration=%ums, cmd=%u\n",
                 relayIndex, durationMs, command);
    
    // Validate and execute command
    if (relayIndex < MAX_RELAYS || relayIndex == RELAY_INDEX_ALL) {
        if (commandCallback) {
            commandCallback(relayIndex, durationMs, command);
        }
        
        // Update local state
        if (relayIndex == RELAY_INDEX_ALL) {
            for (int i = 0; i < MAX_RELAYS; i++) {
                updateRelayState(i, durationMs, command);
            }
        } else {
            updateRelayState(relayIndex, durationMs, command);
        }
    } else {
        Serial.printf("Invalid relay index: %u\n", relayIndex);
    }
}
```

### Connection Management

```cpp
void PicoMqttRelayClient::attemptConnection() {
    Serial.println("Attempting MQTT connection...");
    
    try {
        // Set client credentials
        mqttClient.setClientId(clientId.c_str());
        if (!username.isEmpty() && !password.isEmpty()) {
            mqttClient.setCredentials(username.c_str(), password.c_str());
        }
        
        // Connect to broker
        if (mqttClient.begin()) {
            isConnected = true;
            lastConnectTime = millis();
            Serial.println("MQTT connected successfully");
            
            // Publish connection status
            publishSystemStatus();
        } else {
            Serial.println("MQTT connection failed");
            isConnected = false;
        }
    } catch (const std::exception& e) {
        Serial.print("MQTT connection error: ");
        Serial.println(e.what());
        isConnected = false;
    }
}
```

## Configuration Management

### Existing Configuration (Preserved)

```cpp
// From mqtt_config.h - No changes needed
#define MQTT_BROKER_IP "192.168.4.1"
#define MQTT_BROKER_PORT 1883
#define MQTT_CLIENT_ID_RELAY "mushroom_farm_relay"
#define MQTT_USERNAME "mushroom"
#define MQTT_PASSWORD "farm123"
#define MQTT_TOPIC_RELAYS_CONTROL "mushroom_farm/relays/control"
#define MQTT_TOPIC_RELAYS_STATUS "mushroom_farm/relays/status"
```

### New Configuration Parameters

```cpp
// Add to mqtt_config.h
#define MQTT_CONNECT_TIMEOUT 5000      // 5 seconds
#define MQTT_RECONNECT_DELAY 3000      // 3 seconds
#define MQTT_KEEPALIVE_INTERVAL 60     // 60 seconds
#define MQTT_CLEAN_SESSION true
```

## Memory Optimization

### Current vs Target Memory Usage

| Component | Current (sMQTT) | Target (PicoMQTT) | Savings |
|-----------|----------------|-------------------|---------|
| Code Size | ~12KB | ~8KB | 33% |
| RAM Usage | ~4KB | ~2KB | 50% |
| Stack Usage | ~1KB | ~512B | 49% |
| Heap Usage | ~2KB | ~1KB | 50% |

### Optimization Techniques

1. **Stream-based JSON Parsing:**
   - Avoid buffer copies
   - Parse directly from network stream
   - Reduce memory allocation

2. **Efficient String Handling:**
   - Use String references where possible
   - Avoid unnecessary string copies
   - Use const char* for static strings

3. **Minimal State Tracking:**
   - Only track essential relay state
   - Use bitfields for boolean states
   - Optimize timer storage

## Testing Strategy

### Unit Tests

1. **MQTT Connection Tests**
   - Test successful connection
   - Test connection failure handling
   - Test reconnection logic

2. **JSON Parsing Tests**
   - Test valid JSON commands
   - Test invalid JSON formats
   - Test missing fields
   - Test type mismatches

3. **Relay Command Tests**
   - Test individual relay control
   - Test all relays control
   - Test pulse commands with timers
   - Test command validation

### Integration Tests

1. **End-to-End Testing**
   - ESP8266 connects to ESP32 broker
   - Subscribes to control topic
   - Receives and processes commands
   - Publishes status updates

2. **Stress Testing**
   - High frequency command processing
   - Connection interruption recovery
   - Memory leak detection

3. **Performance Testing**
   - Command processing latency
   - Memory usage profiling
   - CPU utilization

## Migration Checklist

- [ ] Remove sMQTTBroker dependency
- [ ] Implement PicoMqttRelayClient class
- [ ] Update main application integration
- [ ] Preserve existing configuration
- [ ] Implement comprehensive error handling
- [ ] Add detailed logging
- [ ] Create unit tests
- [ ] Perform integration testing
- [ ] Optimize memory usage
- [ ] Document new implementation
- [ ] Update user guide

## Success Metrics

1. **Functional Completion**
   - All existing features working
   - No regressions in functionality
   - Improved error handling

2. **Performance Improvement**
   - 30%+ reduction in memory usage
   - Faster command processing
   - More reliable connections

3. **Code Quality**
   - Reduced complexity
   - Better documentation
   - Improved maintainability
   - Comprehensive test coverage

4. **User Experience**
   - Seamless transition
   - No configuration changes required
   - Improved reliability
   - Better error reporting