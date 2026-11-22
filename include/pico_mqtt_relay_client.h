#ifndef PICO_MQTT_RELAY_CLIENT_H
#define PICO_MQTT_RELAY_CLIENT_H

#include <PicoMQTT.h>
#include <ArduinoJson.h>
#include "relay_command.h"
#include "mqtt_config.h"

/**
 * @brief PicoMQTT-based Relay Client class for the ESP8266
 * @details Manages MQTT client functionality using PicoMQTT library for receiving relay commands
 */
class PicoMqttRelayClient {
private:
    PicoMQTT::Client* mqttClient;
    bool isInitialized;
    bool isConnected;
    unsigned long lastConnectTime;
    unsigned long lastReconnectAttempt;
    unsigned long lastStatusTime;
    
    // Connection settings
    String brokerIp;
    uint16_t brokerPort;
    String clientId;
    String username;
    String password;
    
    // Relay state tracking
    bool relayStates[MAX_RELAYS];
    unsigned long relayEndTimes[MAX_RELAYS];
    
    // Callback function for relay commands
    typedef void (*RelayCommandCallback)(uint8_t relayIndex, uint32_t durationMs, uint8_t command);
    RelayCommandCallback commandCallback;
    
    // Callback function for time sync
    typedef void (*TimeSyncCallback)(uint32_t unixTime);
    TimeSyncCallback timeSyncCallback;
    
    // Callback function for time request
    typedef void (*TimeRequestCallback)();
    TimeRequestCallback timeRequestCallback;
    
    // Internal methods
    void attemptConnection();
    void handleRelayCommand(char * topic, PicoMQTT::IncomingPacket & packet);
    void handleFanCommand(char * topic, PicoMQTT::IncomingPacket & packet);
    void handleTimeSync(char * topic, PicoMQTT::IncomingPacket & packet);
    void handleRelaySchedule(char * topic, PicoMQTT::IncomingPacket & packet);
    void updateRelayState(uint8_t relayIndex, uint32_t durationMs, uint8_t command);
    void publishSystemStatus();
    void checkForRelayCommands();
    
public:
    PicoMqttRelayClient();
    ~PicoMqttRelayClient();
    
    /**
     * @brief Initialize PicoMQTT relay client
     * @param brokerIp IP address of MQTT broker
     * @param brokerPort Port of MQTT broker
     * @param clientId Client ID for this device
     * @param username Username for authentication
     * @param password Password for authentication
     * @return true if initialization successful, false otherwise
     */
    bool initialize(const String& brokerIp, uint16_t brokerPort, 
                   const String& clientId, const String& username, 
                   const String& password);
    
    /**
     * @brief Update PicoMQTT relay client (handle connections, subscriptions, etc.)
     */
    void update();
    
    /**
     * @brief Check if MQTT client is connected
     * @return true if connected, false otherwise
     */
    bool isConnectedToBroker() const;
    
    /**
     * @brief Get connection status string
     * @return Status information string
     */
    String getStatusString() const;
    
    /**
     * @brief Set callback function for relay commands
     * @param callback Function to call when relay command is received
     */
    void setCommandCallback(RelayCommandCallback callback);
    
    /**
     * @brief Set callback function for time sync
     * @param callback Function to call when time sync message is received
     */
    void setTimeSyncCallback(TimeSyncCallback callback);
    
    /**
     * @brief Set callback function for time request
     * @param callback Function to call when time request is received
     */
    void setTimeRequestCallback(TimeRequestCallback callback);
    
    /**
     * @brief Get the current connection status
     * @return true if connected, false otherwise
     */
    bool isReady() const;
    
    /**
     * @brief Publish a relay status message
     * @param relayIndex Relay index (0-7)
     * @param state Current relay state
     */
    void publishRelayStatus(uint8_t relayIndex, bool state);
    
    /**
     * @brief Publish fan status message
     */
    void publishFanStatus();
    
    /**
     * @brief Publish all relay schedule configs to the schedule/status topic
     */
    void publishRelayScheduleStatus();
    
    /**
     * @brief Publish full relay status (state, remaining pulse time, schedule)
     */
    void publishRelayFullStatus();
    
    /**
     * @brief Get the last connection time
     * @return Last connection timestamp
     */
    unsigned long getLastConnectTime() const;
    
    /**
     * @brief Get the client ID
     * @return Client ID string
     */
    String getClientId() const;
    
    /**
     * @brief Get the broker IP
     * @return Broker IP string
     */
    String getBrokerIp() const;
    
    /**
     * @brief Get the broker port
     * @return Broker port number
     */
    uint16_t getBrokerPort() const;
    
    /**
     * @brief Publish a message to a topic
     * @param topic Topic to publish to
     * @param payload Message payload
     * @return true if published successfully
     */
    bool publishMessage(const char* topic, const String& payload);
    
    /**
     * @brief Check and fix connection issues
     * @return true if connection is healthy
     */
    bool checkAndFixConnection();
    
    /**
     * @brief Check relay timers and turn off relays that have completed their pulse
     */
    void checkRelayTimers();
    
    /**
     * @brief Set relay state
     * @param relayIndex Relay index (0-7)
     * @param state true = ON, false = OFF
     */
    void setRelayState(uint8_t relayIndex, bool state);
    
    /**
     * @brief Get relay state
     * @param relayIndex Relay index (0-7)
     * @return true if ON, false if OFF
     */
    bool getRelayState(uint8_t relayIndex) const;
};

#endif // PICO_MQTT_RELAY_CLIENT_H