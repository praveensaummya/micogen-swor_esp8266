#ifndef RELAY_COMMAND_H
#define RELAY_COMMAND_H

#include <Arduino.h>
#include <stdint.h>

// Relay command constants
constexpr uint8_t MAGIC_BYTE = 0xAB;
constexpr uint8_t MAX_RELAYS = 8;
constexpr uint8_t RELAY_INDEX_ALL = 0xFF;

// Command types
constexpr uint8_t CMD_OFF = 0;
constexpr uint8_t CMD_ON = 1;
constexpr uint8_t CMD_PULSE = 2;

// Structure for relay control commands (packed to ensure consistent size)
#pragma pack(push, 1)
struct RelayCommand {
    uint8_t magic;        // Magic byte: 0xAB for validation
    uint8_t relayIndex;   // 0-7: Which relay to control (255 = all)
    uint32_t durationMs;  // Duration in milliseconds (0 = turn off)
    uint8_t command;      // 0=OFF, 1=ON, 2=PULSE
    uint8_t checksum;     // XOR checksum of previous fields
} __attribute__((packed));
#pragma pack(pop)

// Compile-time size check
static_assert(sizeof(RelayCommand) <= 250, "RelayCommand structure exceeds ESP-NOW max size");

/**
 * @brief Calculate XOR checksum for RelayCommand
 * @param cmd Pointer to the command structure
 * @return XOR checksum of magic, relayIndex, durationMs (low 3 bytes), and command
 */
inline uint8_t calculateRelayCommandChecksum(const RelayCommand* cmd) {
    uint8_t checksum = cmd->magic ^ cmd->relayIndex;
    checksum ^= (cmd->durationMs & 0xFF);
    checksum ^= ((cmd->durationMs >> 8) & 0xFF);
    checksum ^= ((cmd->durationMs >> 16) & 0xFF);
    checksum ^= cmd->command;
    return checksum;
}

/**
 * @brief Validate a relay command
 * @param cmd Pointer to the command structure
 * @return true if valid, false otherwise
 */
inline bool validateRelayCommand(const RelayCommand* cmd) {
    // Check magic byte
    if (cmd->magic != MAGIC_BYTE) {
        return false;
    }
    
    // Check relay index
    if (cmd->relayIndex >= MAX_RELAYS && cmd->relayIndex != RELAY_INDEX_ALL) {
        return false;
    }
    
    // Check command type
    if (cmd->command > CMD_PULSE) {
        return false;
    }
    
    // Verify checksum
    uint8_t expectedChecksum = calculateRelayCommandChecksum(cmd);
    if (cmd->checksum != expectedChecksum) {
        return false;
    }
    
    return true;
}

/**
 * @brief Create a relay command structure
 * @param relayIndex Index of the relay (0-7) or 255 for all
 * @param durationMs Duration in milliseconds (0 for OFF)
 * @param command Command type (CMD_OFF, CMD_ON, CMD_PULSE)
 * @return Complete RelayCommand structure with checksum
 */
inline RelayCommand createRelayCommand(uint8_t relayIndex, uint32_t durationMs, uint8_t command) {
    RelayCommand cmd;
    cmd.magic = MAGIC_BYTE;
    cmd.relayIndex = relayIndex;
    cmd.durationMs = durationMs;
    cmd.command = command;
    cmd.checksum = calculateRelayCommandChecksum(&cmd);
    return cmd;
}

#endif // RELAY_COMMAND_H
