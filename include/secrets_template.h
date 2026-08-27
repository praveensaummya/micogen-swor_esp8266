#ifndef SECRETS_TEMPLATE_H
#define SECRETS_TEMPLATE_H

// =====================================================================
//  CREDENTIALS TEMPLATE
//
//  How to use:
//    1. cp include/secrets_template.h include/secrets.h
//    2. Fill in your real credentials below.
//    3. include/secrets.h is gitignored - your secrets never leave
//       your machine.
//
//  These MUST match the values compiled into brain_esp32_cam and
//  mr_farm_ccp for the farm network to come up.
// =====================================================================

// --- Farm network softAP hosted by the brain hub (this node joins it) ---
#define MQTT_BROKER_SSID "MushroomFarm_AP"
#define MQTT_BROKER_PASSWORD "CHANGE_ME_AP_PASSWORD"

// --- MQTT credentials accepted by the brain's PicoMQTT broker ---
#define MQTT_USERNAME "mushroom"
#define MQTT_PASSWORD "CHANGE_ME_MQTT_PASSWORD"

#endif // SECRETS_TEMPLATE_H
