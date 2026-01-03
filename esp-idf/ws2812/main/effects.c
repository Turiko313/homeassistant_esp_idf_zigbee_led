/*
 * Systeme d'effets pour ruban LED WS2812
 * Inspire des effets ESPHome
 */

#include "effects.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_random.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

static const char *TAG = "EFFECTS";

/* Variables globales */
static led_strip_handle_t g_led_strip = NULL;
static uint16_t g_num_leds = 0;
static effect_config_t g_effect_config = {
    .type = EFFECT_NONE,
    .speed = 128,
    .active = false
};
static rgb_color_t g_base_color = {255, 255, 255};
static uint8_t g_brightness = 255;
static TaskHandle_t g_effect_task_handle = NULL;
static TaskHandle_t g_identify_task_handle = NULL;
static bool g_identify_running = false;

// Buffer pour stocker l'etat de chaque LED
static uint8_t *g_led_brightness = NULL;
static uint8_t *g_led_heat = NULL;  // Pour effet fire

// Segments
static segment_config_t g_segments[MAX_SEGMENTS] = {0};
static bool g_segments_mode = false;

/* ==================== Fonctions utilitaires ==================== */

static void hsv_to_rgb(uint16_t h, uint8_t s, uint8_t v, uint8_t *r, uint8_t *g, uint8_t *b)
{
    if (s == 0) {
        *r = *g = *b = v;
        return;
    }

    uint8_t region = h / 60;
    uint8_t remainder = (h % 60) * 255 / 60;
    
    uint8_t p = (v * (255 - s)) / 255;
    uint8_t q = (v * (255 - ((s * remainder) / 255))) / 255;
    uint8_t t = (v * (255 - ((s * (255 - remainder)) / 255))) / 255;

    switch (region) {
        case 0: *r = v; *g = t; *b = p; break;
        case 1: *r = q; *g = v; *b = p; break;
        case 2: *r = p; *g = v; *b = t; break;
        case 3: *r = p; *g = q; *b = v; break;
        case 4: *r = t; *g = p; *b = v; break;
        default: *r = v; *g = p; *b = q; break;
    }
}

// Conversion heat (0-255) vers couleur feu
static void heat_to_rgb(uint8_t heat, uint8_t *r, uint8_t *g, uint8_t *b)
{
    if (heat < 85) {
        *r = heat * 3;
        *g = 0;
        *b = 0;
    } else if (heat < 170) {
        *r = 255;
        *g = (heat - 85) * 3;
        *b = 0;
    } else {
        *r = 255;
        *g = 255;
        *b = (heat - 170) * 3;
    }
}

/* ==================== Effets ==================== */

/* Effet 1 : Rainbow */
static void effect_rainbow(uint32_t frame, uint16_t start, uint16_t end)
{
    uint16_t len = end - start;
    for (uint16_t i = start; i < end; i++) {
        uint16_t hue = ((frame * 3) + ((i - start) * 360 / len)) % 360;
        uint8_t r, g, b;
        hsv_to_rgb(hue, 255, 255, &r, &g, &b);
        r = (r * g_brightness) / 255;
        g = (g * g_brightness) / 255;
        b = (b * g_brightness) / 255;
        led_strip_set_pixel(g_led_strip, i, r, g, b);
    }
}

/* Effet 2 : Strobe */
static void effect_strobe(uint32_t frame, uint16_t start, uint16_t end, rgb_color_t *color)
{
    bool on = (frame % 2) == 0;
    for (uint16_t i = start; i < end; i++) {
        if (on) {
            uint8_t r = (color->r * g_brightness) / 255;
            uint8_t g = (color->g * g_brightness) / 255;
            uint8_t b = (color->b * g_brightness) / 255;
            led_strip_set_pixel(g_led_strip, i, r, g, b);
        } else {
            led_strip_set_pixel(g_led_strip, i, 0, 0, 0);
        }
    }
}

/* Effet 3 : Twinkle */
static void effect_twinkle(uint32_t frame, uint16_t start, uint16_t end, rgb_color_t *color)
{
    if (g_led_brightness == NULL) return;
    
    for (uint16_t i = start; i < end; i++) {
        uint32_t rand_val = esp_random();
        if ((rand_val % 100) < 8) {
            g_led_brightness[i] = (g_led_brightness[i] == 0) ? (180 + (rand_val % 76)) : 0;
        }
        uint8_t total = (g_led_brightness[i] * g_brightness) / 255;
        uint8_t r = (color->r * total) / 255;
        uint8_t g = (color->g * total) / 255;
        uint8_t b = (color->b * total) / 255;
        led_strip_set_pixel(g_led_strip, i, r, g, b);
    }
}

/* Effet 4 : Fire */
static void effect_fire(uint32_t frame, uint16_t start, uint16_t end)
{
    if (g_led_heat == NULL) return;
    
    uint16_t len = end - start;
    
    // Refroidissement aleatoire
    for (uint16_t i = start; i < end; i++) {
        uint8_t cool = (esp_random() % 40) + 10;
        if (g_led_heat[i] > cool) {
            g_led_heat[i] -= cool;
        } else {
            g_led_heat[i] = 0;
        }
    }
    
    // Diffusion vers le haut
    for (uint16_t i = end - 1; i >= start + 2; i--) {
        g_led_heat[i] = (g_led_heat[i - 1] + g_led_heat[i - 2] * 2) / 3;
    }
    
    // Nouvelles flammes en bas
    if ((esp_random() % 100) < 60) {
        uint16_t spark = start + (esp_random() % 3);
        if (spark < end) {
            g_led_heat[spark] = 200 + (esp_random() % 55);
        }
    }
    
    // Afficher
    for (uint16_t i = start; i < end; i++) {
        uint8_t r, g, b;
        heat_to_rgb((g_led_heat[i] * g_brightness) / 255, &r, &g, &b);
        led_strip_set_pixel(g_led_strip, i, r, g, b);
    }
}

/* Effet 5 : Meteor */
static void effect_meteor(uint32_t frame, uint16_t start, uint16_t end, rgb_color_t *color)
{
    uint16_t len = end - start;
    uint16_t meteor_size = len / 6;
    if (meteor_size < 3) meteor_size = 3;
    
    uint16_t pos = (frame * 2) % (len + meteor_size * 2);
    
    // Fade tout le ruban
    for (uint16_t i = start; i < end; i++) {
        if ((esp_random() % 10) > 3) {
            uint8_t r, g, b;
            // Lire et diminuer (fade)
            // Simplification: on met juste a 0 les anciennes positions
        }
        led_strip_set_pixel(g_led_strip, i, 0, 0, 0);
    }
    
    // Dessiner le meteor
    for (uint16_t i = 0; i < meteor_size; i++) {
        int16_t led_pos = start + pos - i;
        if (led_pos >= start && led_pos < end) {
            uint8_t fade = 255 - (i * 255 / meteor_size);
            uint8_t r = (color->r * fade * g_brightness) / (255 * 255);
            uint8_t g = (color->g * fade * g_brightness) / (255 * 255);
            uint8_t b = (color->b * fade * g_brightness) / (255 * 255);
            led_strip_set_pixel(g_led_strip, led_pos, r, g, b);
        }
    }
}

/* Effet 6 : Breathing */
static void effect_breathing(uint32_t frame, uint16_t start, uint16_t end, rgb_color_t *color)
{
    // Sinusoide pour respiration douce
    float breath = (sin(frame * 0.05f) + 1.0f) / 2.0f;
    uint8_t intensity = (uint8_t)(breath * g_brightness);
    
    for (uint16_t i = start; i < end; i++) {
        uint8_t r = (color->r * intensity) / 255;
        uint8_t g = (color->g * intensity) / 255;
        uint8_t b = (color->b * intensity) / 255;
        led_strip_set_pixel(g_led_strip, i, r, g, b);
    }
}

/* Effet 7 : Color Wipe */
static void effect_color_wipe(uint32_t frame, uint16_t start, uint16_t end, rgb_color_t *color)
{
    uint16_t len = end - start;
    uint16_t wipe_pos = frame % (len * 2);
    
    for (uint16_t i = start; i < end; i++) {
        uint16_t rel_pos = i - start;
        bool on;
        
        if (wipe_pos < len) {
            on = (rel_pos <= wipe_pos);
        } else {
            on = (rel_pos > (wipe_pos - len));
        }
        
        if (on) {
            uint8_t r = (color->r * g_brightness) / 255;
            uint8_t g = (color->g * g_brightness) / 255;
            uint8_t b = (color->b * g_brightness) / 255;
            led_strip_set_pixel(g_led_strip, i, r, g, b);
        } else {
            led_strip_set_pixel(g_led_strip, i, 0, 0, 0);
        }
    }
}

/* ==================== Execution des effets ==================== */

static void run_effect(effect_type_t type, uint32_t frame, uint16_t start, uint16_t end, 
                       rgb_color_t *color)
{
    switch (type) {
        case EFFECT_RAINBOW:
            effect_rainbow(frame, start, end);
            break;
        case EFFECT_STROBE:
            effect_strobe(frame, start, end, color);
            break;
        case EFFECT_TWINKLE:
            effect_twinkle(frame, start, end, color);
            break;
        case EFFECT_FIRE:
            effect_fire(frame, start, end);
            break;
        case EFFECT_METEOR:
            effect_meteor(frame, start, end, color);
            break;
        case EFFECT_BREATHING:
            effect_breathing(frame, start, end, color);
            break;
        case EFFECT_COLOR_WIPE:
            effect_color_wipe(frame, start, end, color);
            break;
        default:
            break;
    }
}

/* Tache FreeRTOS pour gerer les effets */
static void effect_task(void *pvParameters)
{
    uint32_t frame = 0;
    
    ESP_LOGI(TAG, "Tache d'effets demarree");
    
    while (1) {
        if (g_led_strip != NULL) {
            if (g_segments_mode) {
                // Mode segments: chaque segment a son propre effet
                for (int s = 0; s < MAX_SEGMENTS; s++) {
                    if (g_segments[s].active && g_segments[s].end > g_segments[s].start) {
                        run_effect(g_segments[s].effect, frame,
                                   g_segments[s].start, g_segments[s].end,
                                   &g_segments[s].color);
                    }
                }
                led_strip_refresh(g_led_strip);
                frame++;
                vTaskDelay(pdMS_TO_TICKS(30));
            } else if (g_effect_config.active) {
                // Mode global
                run_effect(g_effect_config.type, frame, 0, g_num_leds, &g_base_color);
                led_strip_refresh(g_led_strip);
                frame++;
                
                uint32_t delay_ms = 200 - ((g_effect_config.speed * 180) / 255);
                if (delay_ms < 20) delay_ms = 20;
                vTaskDelay(pdMS_TO_TICKS(delay_ms));
            } else {
                frame = 0;
                vTaskDelay(pdMS_TO_TICKS(100));
            }
        } else {
            vTaskDelay(pdMS_TO_TICKS(100));
        }
    }
}

/* Tache d'identification */
static void identify_task(void *pvParameters)
{
    uint16_t duration_sec = (uint32_t)pvParameters;
    effect_config_t saved_cfg = g_effect_config;
    rgb_color_t saved_base = g_base_color;
    uint8_t saved_brightness = g_brightness;

    g_effect_config.active = false;
    g_effect_config.type = EFFECT_NONE;

    for (uint16_t i = 0; i < duration_sec * 4; i++) {
        bool on = (i % 2) == 0;
        for (int j = 0; j < g_num_leds; j++) {
            if (on) {
                led_strip_set_pixel(g_led_strip, j, 255, 255, 255);
            } else {
                led_strip_set_pixel(g_led_strip, j, 0, 0, 0);
            }
        }
        led_strip_refresh(g_led_strip);
        vTaskDelay(pdMS_TO_TICKS(250));
    }

    led_strip_clear(g_led_strip);
    led_strip_refresh(g_led_strip);

    g_base_color = saved_base;
    g_brightness = saved_brightness;
    if (saved_cfg.active && saved_cfg.type != EFFECT_NONE) {
        g_effect_config.type = saved_cfg.type;
        g_effect_config.speed = saved_cfg.speed;
        g_effect_config.active = true;
    }

    g_identify_running = false;
    g_identify_task_handle = NULL;
    vTaskDelete(NULL);
}

/* ==================== API publique ==================== */

void effects_init(led_strip_handle_t strip, uint16_t num_leds)
{
    g_led_strip = strip;
    g_num_leds = num_leds;
    
    if (g_led_brightness != NULL) free(g_led_brightness);
    if (g_led_heat != NULL) free(g_led_heat);
    
    g_led_brightness = (uint8_t *)calloc(num_leds, sizeof(uint8_t));
    g_led_heat = (uint8_t *)calloc(num_leds, sizeof(uint8_t));
    
    if (g_led_brightness == NULL || g_led_heat == NULL) {
        ESP_LOGE(TAG, "Echec allocation buffers LED");
    }
    
    // Initialiser segments par defaut
    for (int i = 0; i < MAX_SEGMENTS; i++) {
        g_segments[i].active = false;
        g_segments[i].start = 0;
        g_segments[i].end = 0;
        g_segments[i].effect = EFFECT_NONE;
        g_segments[i].speed = 128;
        g_segments[i].color = (rgb_color_t){255, 255, 255};
    }
    
    BaseType_t ret = xTaskCreate(effect_task, "effect_task", 4096, NULL, 5, &g_effect_task_handle);
    
    if (ret != pdPASS) {
        ESP_LOGE(TAG, "Echec creation tache d'effet");
        g_effect_task_handle = NULL;
    } else {
        ESP_LOGI(TAG, "Systeme d'effets initialise (%d LEDs, %d segments max)", num_leds, MAX_SEGMENTS);
    }
}

void effects_start(effect_type_t type, uint8_t speed)
{
    if (type >= EFFECT_MAX) {
        ESP_LOGW(TAG, "Type d'effet invalide: %d", type);
        return;
    }
    
    // Reset buffers
    if (g_led_brightness != NULL) memset(g_led_brightness, 0, g_num_leds);
    if (g_led_heat != NULL) memset(g_led_heat, 0, g_num_leds);
    
    g_segments_mode = false;
    g_effect_config.type = type;
    g_effect_config.speed = (speed == 0) ? 128 : speed;
    g_effect_config.active = (type != EFFECT_NONE);
    
    const char *names[] = {"None", "Rainbow", "Strobe", "Twinkle", "Fire", "Meteor", "Breathing", "ColorWipe"};
    if (type < EFFECT_MAX) {
        ESP_LOGI(TAG, "Effet: %s (vitesse=%d)", names[type], g_effect_config.speed);
    }
}

void effects_stop(void)
{
    g_effect_config.active = false;
    g_effect_config.type = EFFECT_NONE;
    g_segments_mode = false;
    ESP_LOGI(TAG, "Effet arrete");
}

void effects_set_base_color(uint8_t r, uint8_t g, uint8_t b)
{
    g_base_color.r = r;
    g_base_color.g = g;
    g_base_color.b = b;
}

void effects_set_brightness(uint8_t brightness)
{
    g_brightness = brightness;
}

void effects_set_speed(uint8_t speed)
{
    g_effect_config.speed = (speed == 0) ? 128 : speed;
}

void effects_identify(uint16_t duration_sec)
{
    if (g_identify_running) return;
    
    g_identify_running = true;
    BaseType_t ret = xTaskCreate(identify_task, "identify_task", 2048, 
                                  (void *)(uint32_t)duration_sec, 5, &g_identify_task_handle);
    if (ret != pdPASS) {
        ESP_LOGE(TAG, "Echec creation tache identify");
        g_identify_running = false;
    }
}

const effect_config_t* effects_get_config(void)
{
    return &g_effect_config;
}

bool effects_is_active(void)
{
    return g_effect_config.active || g_segments_mode;
}

/* ==================== API Segments ==================== */

void effects_set_segment(uint8_t segment_id, uint16_t start, uint16_t end,
                         effect_type_t effect, uint8_t speed,
                         uint8_t r, uint8_t g, uint8_t b)
{
    if (segment_id >= MAX_SEGMENTS) return;
    if (start >= g_num_leds) start = 0;
    if (end > g_num_leds) end = g_num_leds;
    if (start >= end) return;
    
    g_segments[segment_id].start = start;
    g_segments[segment_id].end = end;
    g_segments[segment_id].effect = effect;
    g_segments[segment_id].speed = speed;
    g_segments[segment_id].color = (rgb_color_t){r, g, b};
    g_segments[segment_id].active = true;
    
    g_segments_mode = true;
    g_effect_config.active = false;
    
    ESP_LOGI(TAG, "Segment %d: LEDs %d-%d, effet=%d", segment_id, start, end, effect);
}

void effects_segment_enable(uint8_t segment_id, bool enable)
{
    if (segment_id >= MAX_SEGMENTS) return;
    g_segments[segment_id].active = enable;
    
    // Verifier si au moins un segment est actif
    g_segments_mode = false;
    for (int i = 0; i < MAX_SEGMENTS; i++) {
        if (g_segments[i].active) {
            g_segments_mode = true;
            break;
        }
    }
}

void effects_segments_disable_all(void)
{
    for (int i = 0; i < MAX_SEGMENTS; i++) {
        g_segments[i].active = false;
    }
    g_segments_mode = false;
    ESP_LOGI(TAG, "Tous les segments desactives");
}

bool effects_segments_active(void)
{
    return g_segments_mode;
}
