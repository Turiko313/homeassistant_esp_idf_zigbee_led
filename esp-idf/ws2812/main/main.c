/*
 * ESP32-H2 Zigbee WS2812 LED Strip Controller
 * Version avec support des effets, persistance NVS et segments
 */

#include "main.h"
#include "effects.h"
#include <string.h>
#include <math.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "nvs.h"
#include "esp_check.h"
#include "ha/esp_zigbee_ha_standard.h"
#include "led_strip.h"

// Configuration
#define LED_STRIP_GPIO      5
#define LED_STRIP_LENGTH    60

static const char *TAG = "ZIGBEE_WS2812";
static led_strip_handle_t led_strip = NULL;

static light_state_t light_state = {
    .on_off = false,
    .level = 0,
    .color_x = 0x616B,
    .color_y = 0x607D,
    .effect_id = 0,
    .speed_rainbow = 128,
    .speed_strobe = 128,
    .speed_twinkle = 128,
    .speed_fire = 128,
    .speed_meteor = 128,
    .speed_breathing = 128,
    .speed_colorwipe = 128
};

static uint8_t last_level_non_zero = 254;  // Valeur par defaut: 100% au lieu de ~78%

// Stockage persistant des attributs manufacturer-specific
static uint8_t attr_effect_value = 0;
static uint8_t attr_speed_rainbow = 128;
static uint8_t attr_speed_strobe  = 128;
static uint8_t attr_speed_twinkle = 128;
static uint8_t attr_speed_fire = 128;
static uint8_t attr_speed_meteor = 128;
static uint8_t attr_speed_breathing = 128;
static uint8_t attr_speed_colorwipe = 128;

// Attributs segments (0xF010-0xF017)
// Format segment_config: [start:8][end:8][effect:8][speed:8] = U32
// Format segment_color:  [R:8][G:8][B:8][enabled:8] = U32
static uint32_t attr_segment_0_config = 0;
static uint32_t attr_segment_0_color = 0;
static uint32_t attr_segment_1_config = 0;
static uint32_t attr_segment_1_color = 0;
static uint32_t attr_segment_2_config = 0;
static uint32_t attr_segment_2_color = 0;
static uint32_t attr_segment_3_config = 0;
static uint32_t attr_segment_3_color = 0;

/* ==================== NVS Persistance ==================== */

void nvs_save_state(const light_state_t *state)
{
    nvs_handle_t handle;
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &handle);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "NVS open failed: %s", esp_err_to_name(err));
        return;
    }
    
    nvs_set_u8(handle, NVS_KEY_ON_OFF, state->on_off ? 1 : 0);
    nvs_set_u8(handle, NVS_KEY_LEVEL, state->level);
    nvs_set_u16(handle, NVS_KEY_COLOR_X, state->color_x);
    nvs_set_u16(handle, NVS_KEY_COLOR_Y, state->color_y);
    nvs_set_u8(handle, NVS_KEY_EFFECT, state->effect_id);
    nvs_set_u8(handle, NVS_KEY_SPEED_RAINBOW, state->speed_rainbow);
    nvs_set_u8(handle, NVS_KEY_SPEED_STROBE, state->speed_strobe);
    nvs_set_u8(handle, NVS_KEY_SPEED_TWINKLE, state->speed_twinkle);
    nvs_set_u8(handle, NVS_KEY_SPEED_FIRE, state->speed_fire);
    nvs_set_u8(handle, NVS_KEY_SPEED_METEOR, state->speed_meteor);
    nvs_set_u8(handle, NVS_KEY_SPEED_BREATH, state->speed_breathing);
    nvs_set_u8(handle, NVS_KEY_SPEED_WIPE, state->speed_colorwipe);
    
    // Sauvegarder segments
    nvs_set_u32(handle, "seg0_cfg", attr_segment_0_config);
    nvs_set_u32(handle, "seg0_col", attr_segment_0_color);
    nvs_set_u32(handle, "seg1_cfg", attr_segment_1_config);
    nvs_set_u32(handle, "seg1_col", attr_segment_1_color);
    nvs_set_u32(handle, "seg2_cfg", attr_segment_2_config);
    nvs_set_u32(handle, "seg2_col", attr_segment_2_color);
    nvs_set_u32(handle, "seg3_cfg", attr_segment_3_config);
    nvs_set_u32(handle, "seg3_col", attr_segment_3_color);
    
    nvs_commit(handle);
    nvs_close(handle);
    ESP_LOGI(TAG, "Etat sauvegarde en NVS");
}

void nvs_load_state(light_state_t *state)
{
    nvs_handle_t handle;
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READONLY, &handle);
    if (err != ESP_OK) {
        ESP_LOGI(TAG, "NVS: pas de donnees sauvegardees");
        return;
    }
    
    uint8_t val8;
    uint16_t val16;
    uint32_t val32;
    
    if (nvs_get_u8(handle, NVS_KEY_ON_OFF, &val8) == ESP_OK) state->on_off = (val8 != 0);
    if (nvs_get_u8(handle, NVS_KEY_LEVEL, &val8) == ESP_OK) state->level = val8;
    if (nvs_get_u16(handle, NVS_KEY_COLOR_X, &val16) == ESP_OK) state->color_x = val16;
    if (nvs_get_u16(handle, NVS_KEY_COLOR_Y, &val16) == ESP_OK) state->color_y = val16;
    if (nvs_get_u8(handle, NVS_KEY_EFFECT, &val8) == ESP_OK) state->effect_id = val8;
    if (nvs_get_u8(handle, NVS_KEY_SPEED_RAINBOW, &val8) == ESP_OK) state->speed_rainbow = val8;
    if (nvs_get_u8(handle, NVS_KEY_SPEED_STROBE, &val8) == ESP_OK) state->speed_strobe = val8;
    if (nvs_get_u8(handle, NVS_KEY_SPEED_TWINKLE, &val8) == ESP_OK) state->speed_twinkle = val8;
    if (nvs_get_u8(handle, NVS_KEY_SPEED_FIRE, &val8) == ESP_OK) state->speed_fire = val8;
    if (nvs_get_u8(handle, NVS_KEY_SPEED_METEOR, &val8) == ESP_OK) state->speed_meteor = val8;
    if (nvs_get_u8(handle, NVS_KEY_SPEED_BREATH, &val8) == ESP_OK) state->speed_breathing = val8;
    if (nvs_get_u8(handle, NVS_KEY_SPEED_WIPE, &val8) == ESP_OK) state->speed_colorwipe = val8;
    
    // Charger segments
    if (nvs_get_u32(handle, "seg0_cfg", &val32) == ESP_OK) attr_segment_0_config = val32;
    if (nvs_get_u32(handle, "seg0_col", &val32) == ESP_OK) attr_segment_0_color = val32;
    if (nvs_get_u32(handle, "seg1_cfg", &val32) == ESP_OK) attr_segment_1_config = val32;
    if (nvs_get_u32(handle, "seg1_col", &val32) == ESP_OK) attr_segment_1_color = val32;
    if (nvs_get_u32(handle, "seg2_cfg", &val32) == ESP_OK) attr_segment_2_config = val32;
    if (nvs_get_u32(handle, "seg2_col", &val32) == ESP_OK) attr_segment_2_color = val32;
    if (nvs_get_u32(handle, "seg3_cfg", &val32) == ESP_OK) attr_segment_3_config = val32;
    if (nvs_get_u32(handle, "seg3_col", &val32) == ESP_OK) attr_segment_3_color = val32;
    
    nvs_close(handle);
    ESP_LOGI(TAG, "Etat charge depuis NVS: on=%d, level=%d, effect=%d", 
             state->on_off, state->level, state->effect_id);
}

/* ==================== Helpers ==================== */

static void set_zcl_attr_u8(uint8_t endpoint, uint16_t cluster_id, uint16_t attr_id, uint8_t value)
{
    esp_err_t err = esp_zb_zcl_set_attribute_val(endpoint, cluster_id,
        ESP_ZB_ZCL_CLUSTER_SERVER_ROLE, attr_id, &value, false);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "set_attr 0x%04X/0x%04X failed: %s", cluster_id, attr_id, esp_err_to_name(err));
    }
}

static void reset_effect_to_none(void)
{
    if (light_state.effect_id != EFFECT_NONE) {
        light_state.effect_id = EFFECT_NONE;
        effects_stop();
        attr_effect_value = 0;
        set_zcl_attr_u8(HA_ESP_LIGHT_ENDPOINT, ESP_ZB_ZCL_CLUSTER_ID_COLOR_CONTROL, 0xF000, 0);
        ESP_LOGI(TAG, "Effet remis sur none");
    }
}

static uint8_t get_current_effect_speed(void)
{
    switch (light_state.effect_id) {
        case EFFECT_RAINBOW:    return light_state.speed_rainbow;
        case EFFECT_STROBE:     return light_state.speed_strobe;
        case EFFECT_TWINKLE:    return light_state.speed_twinkle;
        case EFFECT_FIRE:       return light_state.speed_fire;
        case EFFECT_METEOR:     return light_state.speed_meteor;
        case EFFECT_BREATHING:  return light_state.speed_breathing;
        case EFFECT_COLOR_WIPE: return light_state.speed_colorwipe;
        default: return 128;
    }
}

static void xy_to_rgb(uint16_t x, uint16_t y, uint8_t brightness, uint8_t *r, uint8_t *g, uint8_t *b)
{
    float fx = (float)x / 65535.0f;
    float fy = (float)y / 65535.0f;
    if (fy < 0.0001f) fy = 0.0001f;
    
    float z = 1.0f - fx - fy;
    float Y = (float)brightness / 254.0f;
    float X = (Y / fy) * fx;
    float Z = (Y / fy) * z;
    
    float fr = X * 3.2406f + Y * -1.5372f + Z * -0.4986f;
    float fg = X * -0.9689f + Y * 1.8758f + Z * 0.0415f;
    float fb = X * 0.0557f + Y * -0.2040f + Z * 1.0570f;
    
    fr = (fr > 0.0031308f) ? (1.055f * powf(fr, 1.0f/2.4f) - 0.055f) : (12.92f * fr);
    fg = (fg > 0.0031308f) ? (1.055f * powf(fg, 1.0f/2.4f) - 0.055f) : (12.92f * fg);
    fb = (fb > 0.0031308f) ? (1.055f * powf(fb, 1.0f/2.4f) - 0.055f) : (12.92f * fb);
    
    fr = (fr < 0.0f) ? 0.0f : ((fr > 1.0f) ? 1.0f : fr);
    fg = (fg < 0.0f) ? 0.0f : ((fg > 1.0f) ? 1.0f : fg);
    fb = (fb < 0.0f) ? 0.0f : ((fb > 1.0f) ? 1.0f : fb);
    
    *r = (uint8_t)(fr * 255.0f);
    *g = (uint8_t)(fg * 255.0f);
    *b = (uint8_t)(fb * 255.0f);
}

static void update_led_strip(void)
{
    if (!light_state.on_off) {
        ESP_LOGI(TAG, "LED OFF");
        effects_stop();
        led_strip_clear(led_strip);
        led_strip_refresh(led_strip);
        return;
    }
    
    if (effects_segments_active() || (light_state.effect_id != EFFECT_NONE && effects_is_active())) {
        ESP_LOGI(TAG, "Effet/Segments actif");
        return;
    }
    
    uint8_t r, g, b;
    xy_to_rgb(light_state.color_x, light_state.color_y, light_state.level, &r, &g, &b);
    ESP_LOGI(TAG, "LED ON - Level=%d, RGB(%d,%d,%d)", light_state.level, r, g, b);
    
    effects_set_base_color(r, g, b);
    for (int i = 0; i < LED_STRIP_LENGTH; i++) {
        led_strip_set_pixel(led_strip, i, r, g, b);
    }
    led_strip_refresh(led_strip);
}

// Appliquer la config d'un segment depuis les attributs U32
static void apply_segment_from_attrs(uint8_t seg_id, uint32_t config, uint32_t color)
{
    uint8_t start = (config >> 24) & 0xFF;
    uint8_t end = (config >> 16) & 0xFF;
    uint8_t effect = (config >> 8) & 0xFF;
    uint8_t speed = config & 0xFF;
    
    uint8_t r = (color >> 24) & 0xFF;
    uint8_t g = (color >> 16) & 0xFF;
    uint8_t b = (color >> 8) & 0xFF;
    uint8_t enabled = color & 0xFF;
    
    if (enabled && end > start && effect < EFFECT_MAX) {
        effects_set_segment(seg_id, start, end, (effect_type_t)effect, speed, r, g, b);
        ESP_LOGI(TAG, "Segment %d: %d-%d, effet=%d, speed=%d, RGB(%d,%d,%d)", 
                 seg_id, start, end, effect, speed, r, g, b);
    } else {
        effects_segment_enable(seg_id, false);
        ESP_LOGI(TAG, "Segment %d desactive", seg_id);
    }
}

/* ==================== Zigbee Handlers ==================== */

static esp_err_t zb_attribute_handler(const esp_zb_zcl_set_attr_value_message_t *message)
{
    esp_err_t ret = ESP_OK;
    bool light_changed = false;
    bool save_state = false;

    ESP_RETURN_ON_FALSE(message, ESP_FAIL, TAG, "Message vide");
    ESP_RETURN_ON_FALSE(message->info.status == ESP_ZB_ZCL_STATUS_SUCCESS, ESP_ERR_INVALID_ARG, TAG,
                        "Statut d'erreur (%d)", message->info.status);

    if (message->info.dst_endpoint == HA_ESP_LIGHT_ENDPOINT) {
        // ON/OFF
        if (message->info.cluster == ESP_ZB_ZCL_CLUSTER_ID_ON_OFF) {
            if (message->attribute.id == ESP_ZB_ZCL_ATTR_ON_OFF_ON_OFF_ID &&
                message->attribute.data.type == ESP_ZB_ZCL_ATTR_TYPE_BOOL) {
                bool new_on = message->attribute.data.value ? *(bool *)message->attribute.data.value : light_state.on_off;
                ESP_LOGI(TAG, "ON/OFF -> %s", new_on ? "ON" : "OFF");
                
                if (new_on && !light_state.on_off) {
                    light_state.on_off = true;
                    if (light_state.level == 0) {
                        // Utiliser le dernier niveau non-zero, avec un minimum de 3 (~1%)
                        light_state.level = (last_level_non_zero < 3) ? 3 : last_level_non_zero;
                        effects_set_brightness(light_state.level);
                    }
                } else if (!new_on && light_state.on_off) {
                    light_state.on_off = false;
                    reset_effect_to_none();
                    effects_segments_disable_all();
                } else {
                    light_state.on_off = new_on;
                }
                light_changed = true;
                save_state = true;
            }
        }
        // LEVEL
        else if (message->info.cluster == ESP_ZB_ZCL_CLUSTER_ID_LEVEL_CONTROL) {
            if (message->attribute.id == ESP_ZB_ZCL_ATTR_LEVEL_CONTROL_CURRENT_LEVEL_ID &&
                message->attribute.data.type == ESP_ZB_ZCL_ATTR_TYPE_U8) {
                light_state.level = message->attribute.data.value ? *(uint8_t *)message->attribute.data.value : light_state.level;
                // Garantir un niveau minimum de 3 (~1%) pour eviter de rester a 0
                if (light_state.level > 0) {
                    last_level_non_zero = (light_state.level < 3) ? 3 : light_state.level;
                }
                ESP_LOGI(TAG, "LEVEL -> %d", light_state.level);
                
                effects_set_brightness(light_state.level);
                
                if (light_state.level > 0 && !light_state.on_off) {
                    light_state.on_off = true;
                    set_zcl_attr_u8(HA_ESP_LIGHT_ENDPOINT, ESP_ZB_ZCL_CLUSTER_ID_ON_OFF,
                        ESP_ZB_ZCL_ATTR_ON_OFF_ON_OFF_ID, 1);
                }
                light_changed = true;
                save_state = true;
            }
        }
        // COLOR + EFFECTS + SEGMENTS
        else if (message->info.cluster == ESP_ZB_ZCL_CLUSTER_ID_COLOR_CONTROL) {
            // Color X
            if (message->attribute.id == ESP_ZB_ZCL_ATTR_COLOR_CONTROL_CURRENT_X_ID) {
                light_state.color_x = *(uint16_t *)message->attribute.data.value;
                uint8_t r, g, b;
                xy_to_rgb(light_state.color_x, light_state.color_y, light_state.level, &r, &g, &b);
                effects_set_base_color(r, g, b);
                if (light_state.on_off && light_state.effect_id == EFFECT_NONE && !effects_segments_active()) {
                    for (int i = 0; i < LED_STRIP_LENGTH; i++) led_strip_set_pixel(led_strip, i, r, g, b);
                    led_strip_refresh(led_strip);
                }
                save_state = true;
            }
            // Color Y
            else if (message->attribute.id == ESP_ZB_ZCL_ATTR_COLOR_CONTROL_CURRENT_Y_ID) {
                light_state.color_y = *(uint16_t *)message->attribute.data.value;
                uint8_t r, g, b;
                xy_to_rgb(light_state.color_x, light_state.color_y, light_state.level, &r, &g, &b);
                effects_set_base_color(r, g, b);
                if (light_state.on_off && light_state.effect_id == EFFECT_NONE && !effects_segments_active()) {
                    for (int i = 0; i < LED_STRIP_LENGTH; i++) led_strip_set_pixel(led_strip, i, r, g, b);
                    led_strip_refresh(led_strip);
                }
                save_state = true;
            }
            // Effect (0xF000)
            else if (message->attribute.id == 0xF000) {
                uint8_t new_effect = *(uint8_t *)message->attribute.data.value;
                ESP_LOGI(TAG, "Effet: %d", new_effect);
                
                if (new_effect < EFFECT_MAX) {
                    // Desactiver segments si on active un effet global
                    if (new_effect != EFFECT_NONE) {
                        effects_segments_disable_all();
                    }
                    
                    light_state.effect_id = new_effect;
                    attr_effect_value = new_effect;
                    
                    if (new_effect == EFFECT_NONE) {
                        effects_stop();
                        light_changed = true;
                    } else {
                        if (!light_state.on_off) {
                            light_state.on_off = true;
                            set_zcl_attr_u8(HA_ESP_LIGHT_ENDPOINT, ESP_ZB_ZCL_CLUSTER_ID_ON_OFF,
                                ESP_ZB_ZCL_ATTR_ON_OFF_ON_OFF_ID, 1);
                        }
                        if (light_state.level == 0) {
                            light_state.level = 200;
                            set_zcl_attr_u8(HA_ESP_LIGHT_ENDPOINT, ESP_ZB_ZCL_CLUSTER_ID_LEVEL_CONTROL,
                                ESP_ZB_ZCL_ATTR_LEVEL_CONTROL_CURRENT_LEVEL_ID, light_state.level);
                            effects_set_brightness(light_state.level);
                        }
                        effects_start((effect_type_t)new_effect, get_current_effect_speed());
                    }
                    save_state = true;
                }
            }
            // Speed Rainbow (0xF001)
            else if (message->attribute.id == 0xF001) {
                light_state.speed_rainbow = *(uint8_t *)message->attribute.data.value;
                attr_speed_rainbow = light_state.speed_rainbow;
                if (light_state.effect_id == EFFECT_RAINBOW) effects_set_speed(light_state.speed_rainbow);
                save_state = true;
            }
            // Speed Strobe (0xF002)
            else if (message->attribute.id == 0xF002) {
                light_state.speed_strobe = *(uint8_t *)message->attribute.data.value;
                attr_speed_strobe = light_state.speed_strobe;
                if (light_state.effect_id == EFFECT_STROBE) effects_set_speed(light_state.speed_strobe);
                save_state = true;
            }
            // Speed Twinkle (0xF003)
            else if (message->attribute.id == 0xF003) {
                light_state.speed_twinkle = *(uint8_t *)message->attribute.data.value;
                attr_speed_twinkle = light_state.speed_twinkle;
                if (light_state.effect_id == EFFECT_TWINKLE) effects_set_speed(light_state.speed_twinkle);
                save_state = true;
            }
            // Speed Fire (0xF004)
            else if (message->attribute.id == 0xF004) {
                light_state.speed_fire = *(uint8_t *)message->attribute.data.value;
                attr_speed_fire = light_state.speed_fire;
                if (light_state.effect_id == EFFECT_FIRE) effects_set_speed(light_state.speed_fire);
                save_state = true;
            }
            // Speed Meteor (0xF005)
            else if (message->attribute.id == 0xF005) {
                light_state.speed_meteor = *(uint8_t *)message->attribute.data.value;
                attr_speed_meteor = light_state.speed_meteor;
                if (light_state.effect_id == EFFECT_METEOR) effects_set_speed(light_state.speed_meteor);
                save_state = true;
            }
            // Speed Breathing (0xF006)
            else if (message->attribute.id == 0xF006) {
                light_state.speed_breathing = *(uint8_t *)message->attribute.data.value;
                attr_speed_breathing = light_state.speed_breathing;
                if (light_state.effect_id == EFFECT_BREATHING) effects_set_speed(light_state.speed_breathing);
                save_state = true;
            }
            // Speed Color Wipe (0xF007)
            else if (message->attribute.id == 0xF007) {
                light_state.speed_colorwipe = *(uint8_t *)message->attribute.data.value;
                attr_speed_colorwipe = light_state.speed_colorwipe;
                if (light_state.effect_id == EFFECT_COLOR_WIPE) effects_set_speed(light_state.speed_colorwipe);
                save_state = true;
            }
            // Segment 0 Config (0xF010)
            else if (message->attribute.id == 0xF010) {
                attr_segment_0_config = *(uint32_t *)message->attribute.data.value;
                apply_segment_from_attrs(0, attr_segment_0_config, attr_segment_0_color);
                if (!light_state.on_off) { light_state.on_off = true; }
                save_state = true;
            }
            // Segment 0 Color (0xF011)
            else if (message->attribute.id == 0xF011) {
                attr_segment_0_color = *(uint32_t *)message->attribute.data.value;
                apply_segment_from_attrs(0, attr_segment_0_config, attr_segment_0_color);
                if (!light_state.on_off) { light_state.on_off = true; }
                save_state = true;
            }
            // Segment 1 Config (0xF012)
            else if (message->attribute.id == 0xF012) {
                attr_segment_1_config = *(uint32_t *)message->attribute.data.value;
                apply_segment_from_attrs(1, attr_segment_1_config, attr_segment_1_color);
                if (!light_state.on_off) { light_state.on_off = true; }
                save_state = true;
            }
            // Segment 1 Color (0xF013)
            else if (message->attribute.id == 0xF013) {
                attr_segment_1_color = *(uint32_t *)message->attribute.data.value;
                apply_segment_from_attrs(1, attr_segment_1_config, attr_segment_1_color);
                if (!light_state.on_off) { light_state.on_off = true; }
                save_state = true;
            }
            // Segment 2 Config (0xF014)
            else if (message->attribute.id == 0xF014) {
                attr_segment_2_config = *(uint32_t *)message->attribute.data.value;
                apply_segment_from_attrs(2, attr_segment_2_config, attr_segment_2_color);
                if (!light_state.on_off) { light_state.on_off = true; }
                save_state = true;
            }
            // Segment 2 Color (0xF015)
            else if (message->attribute.id == 0xF015) {
                attr_segment_2_color = *(uint32_t *)message->attribute.data.value;
                apply_segment_from_attrs(2, attr_segment_2_config, attr_segment_2_color);
                if (!light_state.on_off) { light_state.on_off = true; }
                save_state = true;
            }
            // Segment 3 Config (0xF016)
            else if (message->attribute.id == 0xF016) {
                attr_segment_3_config = *(uint32_t *)message->attribute.data.value;
                apply_segment_from_attrs(3, attr_segment_3_config, attr_segment_3_color);
                if (!light_state.on_off) { light_state.on_off = true; }
                save_state = true;
            }
            // Segment 3 Color (0xF017)
            else if (message->attribute.id == 0xF017) {
                attr_segment_3_color = *(uint32_t *)message->attribute.data.value;
                apply_segment_from_attrs(3, attr_segment_3_config, attr_segment_3_color);
                if (!light_state.on_off) { light_state.on_off = true; }
                save_state = true;
            }
        }
    }

    if (light_changed) update_led_strip();
    if (save_state) nvs_save_state(&light_state);

    return ret;
}

static esp_err_t zb_action_handler(esp_zb_core_action_callback_id_t callback_id, const void *message)
{
    if (callback_id == ESP_ZB_CORE_SET_ATTR_VALUE_CB_ID) {
        return zb_attribute_handler((esp_zb_zcl_set_attr_value_message_t *)message);
    }
    return ESP_OK;
}

static void bdb_start_network_steering_cb(uint8_t param)
{
    esp_zb_bdb_start_top_level_commissioning(param);
}

void esp_zb_app_signal_handler(esp_zb_app_signal_t *signal_struct)
{
    uint32_t *p_sg_p = signal_struct->p_app_signal;
    esp_err_t err_status = signal_struct->esp_err_status;
    esp_zb_app_signal_type_t sig_type = *p_sg_p;

    switch (sig_type) {
    case ESP_ZB_ZDO_SIGNAL_SKIP_STARTUP:
        esp_zb_bdb_start_top_level_commissioning(ESP_ZB_BDB_MODE_INITIALIZATION);
        break;
    case ESP_ZB_BDB_SIGNAL_DEVICE_FIRST_START:
    case ESP_ZB_BDB_SIGNAL_DEVICE_REBOOT:
        if (err_status == ESP_OK) {
            if (esp_zb_bdb_is_factory_new()) {
                esp_zb_bdb_start_top_level_commissioning(ESP_ZB_BDB_MODE_NETWORK_STEERING);
            } else {
                ESP_LOGI(TAG, "Redemarrage - restauration etat");
                if (light_state.on_off) {
                    effects_set_brightness(light_state.level);
                    // Restaurer segments si actifs
                    apply_segment_from_attrs(0, attr_segment_0_config, attr_segment_0_color);
                    apply_segment_from_attrs(1, attr_segment_1_config, attr_segment_1_color);
                    apply_segment_from_attrs(2, attr_segment_2_config, attr_segment_2_color);
                    apply_segment_from_attrs(3, attr_segment_3_config, attr_segment_3_color);
                    
                    if (!effects_segments_active() && light_state.effect_id != EFFECT_NONE) {
                        effects_start((effect_type_t)light_state.effect_id, get_current_effect_speed());
                    }
                    update_led_strip();
                }
            }
        }
        break;
    case ESP_ZB_BDB_SIGNAL_STEERING:
        if (err_status == ESP_OK) {
            ESP_LOGI(TAG, "Connecte au reseau Zigbee");
        } else {
            esp_zb_scheduler_alarm((esp_zb_callback_t)bdb_start_network_steering_cb, 
                                   ESP_ZB_BDB_MODE_NETWORK_STEERING, 1000);
        }
        break;
    default:
        break;
    }
}

/* ==================== Zigbee Task ==================== */

static void esp_zb_task(void *pvParameters)
{
    esp_zb_cfg_t zb_nwk_cfg = ESP_ZB_ZED_CONFIG();
    esp_zb_init(&zb_nwk_cfg);

    esp_zb_color_dimmable_light_cfg_t light_cfg = ESP_ZB_DEFAULT_COLOR_DIMMABLE_LIGHT_CONFIG();
    light_cfg.color_cfg.color_mode = 1;
    light_cfg.color_cfg.enhanced_color_mode = 1;
    light_cfg.color_cfg.color_capabilities = 0x0008;
    light_cfg.color_cfg.current_x = light_state.color_x;
    light_cfg.color_cfg.current_y = light_state.color_y;
    light_cfg.on_off_cfg.on_off = light_state.on_off;
    light_cfg.level_cfg.current_level = light_state.level;

    esp_zb_attribute_list_t *basic_cluster = esp_zb_basic_cluster_create(&light_cfg.basic_cfg);
    char manufacturer[] = {11, 'E', 'S', 'P', '3', '2', '-', 'Z', 'i', 'g', 'b', 'e'};
    char model[] = {12, 'W', 'S', '2', '8', '1', '2', '_', 'L', 'i', 'g', 'h', 't'};
    esp_zb_basic_cluster_add_attr(basic_cluster, ESP_ZB_ZCL_ATTR_BASIC_MANUFACTURER_NAME_ID, manufacturer);
    esp_zb_basic_cluster_add_attr(basic_cluster, ESP_ZB_ZCL_ATTR_BASIC_MODEL_IDENTIFIER_ID, model);
    
    esp_zb_attribute_list_t *identify_cluster = esp_zb_identify_cluster_create(&light_cfg.identify_cfg);
    esp_zb_attribute_list_t *groups_cluster = esp_zb_groups_cluster_create(&light_cfg.groups_cfg);
    esp_zb_attribute_list_t *scenes_cluster = esp_zb_scenes_cluster_create(&light_cfg.scenes_cfg);
    esp_zb_attribute_list_t *on_off_cluster = esp_zb_on_off_cluster_create(&light_cfg.on_off_cfg);
    esp_zb_attribute_list_t *level_cluster = esp_zb_level_cluster_create(&light_cfg.level_cfg);
    esp_zb_attribute_list_t *color_cluster = esp_zb_color_control_cluster_create(&light_cfg.color_cfg);
    
    // Attributs effets (0xF000-0xF007)
    esp_zb_cluster_add_manufacturer_attr(color_cluster, ESP_ZB_ZCL_CLUSTER_ID_COLOR_CONTROL,
        0xF000, 0x1234, ESP_ZB_ZCL_ATTR_TYPE_U8, ESP_ZB_ZCL_ATTR_ACCESS_READ_WRITE, &attr_effect_value);
    esp_zb_cluster_add_manufacturer_attr(color_cluster, ESP_ZB_ZCL_CLUSTER_ID_COLOR_CONTROL,
        0xF001, 0x1234, ESP_ZB_ZCL_ATTR_TYPE_U8, ESP_ZB_ZCL_ATTR_ACCESS_READ_WRITE, &attr_speed_rainbow);
    esp_zb_cluster_add_manufacturer_attr(color_cluster, ESP_ZB_ZCL_CLUSTER_ID_COLOR_CONTROL,
        0xF002, 0x1234, ESP_ZB_ZCL_ATTR_TYPE_U8, ESP_ZB_ZCL_ATTR_ACCESS_READ_WRITE, &attr_speed_strobe);
    esp_zb_cluster_add_manufacturer_attr(color_cluster, ESP_ZB_ZCL_CLUSTER_ID_COLOR_CONTROL,
        0xF003, 0x1234, ESP_ZB_ZCL_ATTR_TYPE_U8, ESP_ZB_ZCL_ATTR_ACCESS_READ_WRITE, &attr_speed_twinkle);
    esp_zb_cluster_add_manufacturer_attr(color_cluster, ESP_ZB_ZCL_CLUSTER_ID_COLOR_CONTROL,
        0xF004, 0x1234, ESP_ZB_ZCL_ATTR_TYPE_U8, ESP_ZB_ZCL_ATTR_ACCESS_READ_WRITE, &attr_speed_fire);
    esp_zb_cluster_add_manufacturer_attr(color_cluster, ESP_ZB_ZCL_CLUSTER_ID_COLOR_CONTROL,
        0xF005, 0x1234, ESP_ZB_ZCL_ATTR_TYPE_U8, ESP_ZB_ZCL_ATTR_ACCESS_READ_WRITE, &attr_speed_meteor);
    esp_zb_cluster_add_manufacturer_attr(color_cluster, ESP_ZB_ZCL_CLUSTER_ID_COLOR_CONTROL,
        0xF006, 0x1234, ESP_ZB_ZCL_ATTR_TYPE_U8, ESP_ZB_ZCL_ATTR_ACCESS_READ_WRITE, &attr_speed_breathing);
    esp_zb_cluster_add_manufacturer_attr(color_cluster, ESP_ZB_ZCL_CLUSTER_ID_COLOR_CONTROL,
        0xF007, 0x1234, ESP_ZB_ZCL_ATTR_TYPE_U8, ESP_ZB_ZCL_ATTR_ACCESS_READ_WRITE, &attr_speed_colorwipe);

    // Attributs segments (0xF010-0xF017)
    esp_zb_cluster_add_manufacturer_attr(color_cluster, ESP_ZB_ZCL_CLUSTER_ID_COLOR_CONTROL,
        0xF010, 0x1234, ESP_ZB_ZCL_ATTR_TYPE_U32, ESP_ZB_ZCL_ATTR_ACCESS_READ_WRITE, &attr_segment_0_config);
    esp_zb_cluster_add_manufacturer_attr(color_cluster, ESP_ZB_ZCL_CLUSTER_ID_COLOR_CONTROL,
        0xF011, 0x1234, ESP_ZB_ZCL_ATTR_TYPE_U32, ESP_ZB_ZCL_ATTR_ACCESS_READ_WRITE, &attr_segment_0_color);
    esp_zb_cluster_add_manufacturer_attr(color_cluster, ESP_ZB_ZCL_CLUSTER_ID_COLOR_CONTROL,
        0xF012, 0x1234, ESP_ZB_ZCL_ATTR_TYPE_U32, ESP_ZB_ZCL_ATTR_ACCESS_READ_WRITE, &attr_segment_1_config);
    esp_zb_cluster_add_manufacturer_attr(color_cluster, ESP_ZB_ZCL_CLUSTER_ID_COLOR_CONTROL,
        0xF013, 0x1234, ESP_ZB_ZCL_ATTR_TYPE_U32, ESP_ZB_ZCL_ATTR_ACCESS_READ_WRITE, &attr_segment_1_color);
    esp_zb_cluster_add_manufacturer_attr(color_cluster, ESP_ZB_ZCL_CLUSTER_ID_COLOR_CONTROL,
        0xF014, 0x1234, ESP_ZB_ZCL_ATTR_TYPE_U32, ESP_ZB_ZCL_ATTR_ACCESS_READ_WRITE, &attr_segment_2_config);
    esp_zb_cluster_add_manufacturer_attr(color_cluster, ESP_ZB_ZCL_CLUSTER_ID_COLOR_CONTROL,
        0xF015, 0x1234, ESP_ZB_ZCL_ATTR_TYPE_U32, ESP_ZB_ZCL_ATTR_ACCESS_READ_WRITE, &attr_segment_2_color);
    esp_zb_cluster_add_manufacturer_attr(color_cluster, ESP_ZB_ZCL_CLUSTER_ID_COLOR_CONTROL,
        0xF016, 0x1234, ESP_ZB_ZCL_ATTR_TYPE_U32, ESP_ZB_ZCL_ATTR_ACCESS_READ_WRITE, &attr_segment_3_config);
    esp_zb_cluster_add_manufacturer_attr(color_cluster, ESP_ZB_ZCL_CLUSTER_ID_COLOR_CONTROL,
        0xF017, 0x1234, ESP_ZB_ZCL_ATTR_TYPE_U32, ESP_ZB_ZCL_ATTR_ACCESS_READ_WRITE, &attr_segment_3_color);

    esp_zb_cluster_list_t *cluster_list = esp_zb_zcl_cluster_list_create();
    esp_zb_cluster_list_add_basic_cluster(cluster_list, basic_cluster, ESP_ZB_ZCL_CLUSTER_SERVER_ROLE);
    esp_zb_cluster_list_add_identify_cluster(cluster_list, identify_cluster, ESP_ZB_ZCL_CLUSTER_SERVER_ROLE);
    esp_zb_cluster_list_add_groups_cluster(cluster_list, groups_cluster, ESP_ZB_ZCL_CLUSTER_SERVER_ROLE);
    esp_zb_cluster_list_add_scenes_cluster(cluster_list, scenes_cluster, ESP_ZB_ZCL_CLUSTER_SERVER_ROLE);
    esp_zb_cluster_list_add_on_off_cluster(cluster_list, on_off_cluster, ESP_ZB_ZCL_CLUSTER_SERVER_ROLE);
    esp_zb_cluster_list_add_level_cluster(cluster_list, level_cluster, ESP_ZB_ZCL_CLUSTER_SERVER_ROLE);
    esp_zb_cluster_list_add_color_control_cluster(cluster_list, color_cluster, ESP_ZB_ZCL_CLUSTER_SERVER_ROLE);

    esp_zb_ep_list_t *ep_list = esp_zb_ep_list_create();
    esp_zb_endpoint_config_t ep_config = {
        .endpoint = HA_ESP_LIGHT_ENDPOINT,
        .app_profile_id = ESP_ZB_AF_HA_PROFILE_ID,
        .app_device_id = ESP_ZB_HA_COLOR_DIMMABLE_LIGHT_DEVICE_ID,
        .app_device_version = 0
    };
    esp_zb_ep_list_add_ep(ep_list, cluster_list, ep_config);
    esp_zb_device_register(ep_list);

    esp_zb_core_action_handler_register(zb_action_handler);
    esp_zb_set_primary_network_channel_set(ESP_ZB_PRIMARY_CHANNEL_MASK);
    ESP_ERROR_CHECK(esp_zb_start(false));
    esp_zb_stack_main_loop();
}

/* ==================== Main ==================== */

void app_main(void)
{
    esp_zb_platform_config_t config = {
        .radio_config = ESP_ZB_DEFAULT_RADIO_CONFIG(),
        .host_config = ESP_ZB_DEFAULT_HOST_CONFIG(),
    };

    ESP_ERROR_CHECK(nvs_flash_init());
    ESP_ERROR_CHECK(esp_zb_platform_config(&config));

    nvs_load_state(&light_state);
    
    // Synchroniser attributs
    attr_effect_value = light_state.effect_id;
    attr_speed_rainbow = light_state.speed_rainbow;
    attr_speed_strobe = light_state.speed_strobe;
    attr_speed_twinkle = light_state.speed_twinkle;
    attr_speed_fire = light_state.speed_fire;
    attr_speed_meteor = light_state.speed_meteor;
    attr_speed_breathing = light_state.speed_breathing;
    attr_speed_colorwipe = light_state.speed_colorwipe;

    // LED Strip
    led_strip_config_t strip_config = {
        .strip_gpio_num = LED_STRIP_GPIO,
        .max_leds = LED_STRIP_LENGTH,
        .led_pixel_format = LED_PIXEL_FORMAT_GRB,
        .led_model = LED_MODEL_WS2812,
        .flags.invert_out = false,
    };
    led_strip_rmt_config_t rmt_config = {
        .clk_src = RMT_CLK_SRC_DEFAULT,
        .resolution_hz = 10 * 1000 * 1000,
        .flags.with_dma = false,
    };
    ESP_ERROR_CHECK(led_strip_new_rmt_device(&strip_config, &rmt_config, &led_strip));
    led_strip_clear(led_strip);
    led_strip_refresh(led_strip);
    
    effects_init(led_strip, LED_STRIP_LENGTH);

    ESP_LOGI(TAG, "===================================");
    ESP_LOGI(TAG, "  WS2812 LED Controller v2.1");
    ESP_LOGI(TAG, "  LEDs: %d | Effets: 7 | Segments: 4", LED_STRIP_LENGTH);
    ESP_LOGI(TAG, "===================================");

    xTaskCreate(esp_zb_task, "Zigbee_main", 4096, NULL, 6, NULL);
}
