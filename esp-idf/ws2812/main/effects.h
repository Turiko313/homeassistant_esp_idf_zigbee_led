#ifndef EFFECTS_H
#define EFFECTS_H

#include <stdint.h>
#include <stdbool.h>
#include "led_strip.h"

/* Types d'effets disponibles */
typedef enum {
    EFFECT_NONE = 0,        // Couleur fixe (pas d'animation)
    EFFECT_RAINBOW,         // Arc-en-ciel qui défile
    EFFECT_STROBE,          // Clignotement rapide
    EFFECT_TWINKLE,         // Scintillement aléatoire (étoiles)
    EFFECT_FIRE,            // Effet feu
    EFFECT_METEOR,          // Effet météore/ comète
    EFFECT_BREATHING,       // Respiration (fade in/out)
    EFFECT_COLOR_WIPE,      // Balayage de couleur
    EFFECT_MAX              // Nombre total d'effets
} effect_type_t;

/* Configuration d'un effet */
typedef struct {
    effect_type_t type;
    uint8_t speed;          // 1-255 (vitesse de l'animation)
    bool active;            // true si l'effet est en cours
} effect_config_t;

/* Couleur RGB */
typedef struct {
    uint8_t r;
    uint8_t g;
    uint8_t b;
} rgb_color_t;

/* Configuration des segments */
#define MAX_SEGMENTS 4

typedef struct {
    uint16_t start;         // LED de début du segment
    uint16_t end;           // LED de fin du segment
    effect_type_t effect;   // Effet pour ce segment
    uint8_t speed;          // Vitesse pour ce segment
    rgb_color_t color;      // Couleur pour ce segment
    bool active;            // Segment actif
} segment_config_t;

/**
 * @brief Initialise le système d'effets
 */
void effects_init(led_strip_handle_t strip, uint16_t num_leds);

/**
 * @brief Démarre un effet
 */
void effects_start(effect_type_t type, uint8_t speed);

/**
 * @brief Arrête l'effet en cours
 */
void effects_stop(void);

/**
 * @brief Définit la couleur de base
 */
void effects_set_base_color(uint8_t r, uint8_t g, uint8_t b);

/**
 * @brief Définit la luminosité globale des effets
 */
void effects_set_brightness(uint8_t brightness);

/**
 * @brief Définit la vitesse des effets
 */
void effects_set_speed(uint8_t speed);

/**
 * @brief Démarre l'effet d'identification (clignotement)
 */
void effects_identify(uint16_t duration_sec);

/**
 * @brief Récupère la configuration actuelle de l'effet
 */
const effect_config_t* effects_get_config(void);

/**
 * @brief Vérifie si un effet est actif
 */
bool effects_is_active(void);

/**
 * @brief Configure un segment
 */
void effects_set_segment(uint8_t segment_id, uint16_t start, uint16_t end, 
                         effect_type_t effect, uint8_t speed,
                         uint8_t r, uint8_t g, uint8_t b);

/**
 * @brief Active/desactive un segment
 */
void effects_segment_enable(uint8_t segment_id, bool enable);

/**
 * @brief Desactive tous les segments (mode global)
 */
void effects_segments_disable_all(void);

/**
 * @brief Vérifie si le mode segment est actif
 */
bool effects_segments_active(void);

#endif /* EFFECTS_H */
