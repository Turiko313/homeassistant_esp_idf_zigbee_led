#ifndef MAIN_H
#define MAIN_H

#include "esp_zigbee_core.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <stdbool.h>
#include <stdint.h>

/* ====================== Configuration Zigbee ====================== */

// Politique d'install code (sécurité pour l'appairage)
#define INSTALLCODE_POLICY_ENABLE       false   // false = appairage classique (plus simple pour HA/Z2M)

// Timeout pour End Device (ZED) - évite d'être exclu du réseau si endormi trop longtemps
#define ED_AGING_TIMEOUT                ESP_ZB_ED_AGING_TIMEOUT_64MIN
#define ED_KEEP_ALIVE                   1000    // ms - poll rate vers parent (plus fréquent)

// Endpoint Zigbee pour la lumière (doit être unique si plusieurs endpoints)
#define HA_ESP_LIGHT_ENDPOINT           10

// Canaux autorisés pour le réseau Zigbee (11-26)
#define ESP_ZB_PRIMARY_CHANNEL_MASK     ESP_ZB_TRANSCEIVER_ALL_CHANNELS_MASK

/* ================= Configuration rôle ZED (End Device) ================ */
/* Pour passer en Router (plus stable mais consomme plus), changer ESP_ZB_DEVICE_TYPE_ED 
   en ESP_ZB_DEVICE_TYPE_ROUTER et commenter la section nwk_cfg.zed_cfg */
#define ESP_ZB_ZED_CONFIG()                                             \
    {                                                                   \
        .esp_zb_role = ESP_ZB_DEVICE_TYPE_ED,                           \
        .install_code_policy = INSTALLCODE_POLICY_ENABLE,               \
        .nwk_cfg.zed_cfg = {                                            \
            .ed_timeout = ED_AGING_TIMEOUT,                             \
            .keep_alive = ED_KEEP_ALIVE,                                \
        },                                                              \
    }

/* Config alternative en mode Router (décommenter pour utiliser) */
/*
#define ESP_ZB_ROUTER_CONFIG()                                          \
    {                                                                   \
        .esp_zb_role = ESP_ZB_DEVICE_TYPE_ROUTER,                       \
        .install_code_policy = INSTALLCODE_POLICY_ENABLE,               \
        .nwk_cfg.zczr_cfg = {                                           \
            .max_children = 10,                                         \
        },                                                              \
    }
*/

/* ================= Configuration radio et hôte par défaut =========== */
#define ESP_ZB_DEFAULT_RADIO_CONFIG()                           \
    {                                                           \
        .radio_mode = ZB_RADIO_MODE_NATIVE,                     \
    }

#define ESP_ZB_DEFAULT_HOST_CONFIG()                            \
    {                                                           \
        .host_connection_mode = ZB_HOST_CONNECTION_MODE_NONE,   \
    }

/* ====================== Structure pour l'état de la lumière ====================== */

typedef struct {
    bool on_off;
    uint8_t level;
    uint16_t color_x;           // Coordonnee X CIE 1931 (0-65535, represente 0.0-1.0)
    uint16_t color_y;           // Coordonnee Y CIE 1931 (0-65535, represente 0.0-1.0)
    uint8_t effect_id;          // ID de l'effet actif (0=None, 1=Rainbow, 2=Strobe, 3=Twinkle)
    uint8_t speed_rainbow;      // Vitesse Rainbow (1-255)
    uint8_t speed_strobe;       // Vitesse Strobe (1-255)
    uint8_t speed_twinkle;      // Vitesse Twinkle (1-255)
    uint8_t speed_fire;         // Vitesse Fire (1-255)
    uint8_t speed_meteor;       // Vitesse Meteor (1-255)
    uint8_t speed_breathing;    // Vitesse Breathing (1-255)
    uint8_t speed_colorwipe;    // Vitesse Colorwipe (1-255)
} light_state_t;

/* ====================== NVS Keys ====================== */
#define NVS_NAMESPACE           "ws2812_state"
#define NVS_KEY_ON_OFF          "on_off"
#define NVS_KEY_LEVEL           "level"
#define NVS_KEY_COLOR_X         "color_x"
#define NVS_KEY_COLOR_Y         "color_y"
#define NVS_KEY_EFFECT          "effect"
#define NVS_KEY_SPEED_RAINBOW   "spd_rainbow"
#define NVS_KEY_SPEED_STROBE    "spd_strobe"
#define NVS_KEY_SPEED_TWINKLE   "spd_twinkle"
#define NVS_KEY_SPEED_FIRE      "spd_fire"
#define NVS_KEY_SPEED_METEOR    "spd_meteor"
#define NVS_KEY_SPEED_BREATH    "spd_breath"
#define NVS_KEY_SPEED_WIPE      "spd_wipe"

/* ====================== Fonctions NVS ====================== */
void nvs_save_state(const light_state_t *state);
void nvs_load_state(light_state_t *state);

#endif /* MAIN_H */