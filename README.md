# Zigbee LED Strip Controller - ESP32-H2

Controleur Zigbee pour rubans LED WS2812 avec ESP32-H2, compatible Home Assistant et Zigbee2MQTT.

---

## Demarrage rapide

### Materiel requis
- **ESP32-H2** (module avec antenne Zigbee)
- **Ruban LED WS2812/WS2812B** (5V)
- **Alimentation 5V**

**Connexions :** GPIO 5 ? DIN | GND ? GND | 5V ? 5V

### Compiler et flasher
```bash
cd esp-idf/ws2812
idf.py set-target esp32h2
idf.py -p COM5 erase-flash && idf.py build && idf.py -p COM5 flash
```

---

## Fonctionnalites

| Fonctionnalite | Description |
|----------------|-------------|
| ON/OFF | Allumer/eteindre |
| Brightness | Luminosite 0-254 |
| Color XY | Couleur CIE 1931 |
| Effets | 7 effets animes |
| Persistance NVS | Sauvegarde etat au reboot |
| Segments | 4 zones independantes via Z2M/HA |

### Effets disponibles

| ID | Effet | Description |
|----|-------|-------------|
| 0 | none | Couleur fixe |
| 1 | rainbow | Arc-en-ciel defilant |
| 2 | strobe | Clignotement rapide |
| 3 | twinkle | Scintillement etoiles |
| 4 | fire | Effet feu |
| 5 | meteor | Comete defilante |
| 6 | breathing | Respiration (fade) |
| 7 | colorwipe | Balayage couleur |

---

## Segments

Les segments permettent de diviser votre ruban LED en **4 zones independantes** (0-3), chacune pouvant avoir :
- Son propre **effet** (rainbow, fire, etc.)
- Sa propre **couleur** RGB
- Sa propre **vitesse** d'animation
- Son propre etat **actif/inactif**

> **Note :** Quand au moins un segment est actif, les effets globaux sont desactives automatiquement.

### Configuration via Home Assistant

**Service MQTT Publish :**
```yaml
service: mqtt.publish
data:
  topic: zigbee2mqtt/FRIENDLY_NAME/set
  payload: >
    {"segment_0": {"start": 0, "end": 20, "effect": 1, "speed": 128, "r": 255, "g": 0, "b": 0, "enabled": true}}
```

**Ou via Developer Tools > States > entity > Set :**
```json
{
  "segment_0": "{\"start\":0,\"end\":20,\"effect\":1,\"speed\":128,\"r\":255,\"g\":0,\"b\":0,\"enabled\":true}"
}
```

### Parametres segment

| Parametre | Type | Plage | Description |
|-----------|------|-------|-------------|
| `start` | int | 0-255 | Index LED de debut (inclus) |
| `end` | int | 0-255 | Index LED de fin (exclus) |
| `effect` | int | 0-7 | ID de l'effet (voir tableau effets) |
| `speed` | int | 1-255 | Vitesse animation (1=lent, 255=rapide) |
| `r` | int | 0-255 | Composante rouge RGB |
| `g` | int | 0-255 | Composante verte RGB |
| `b` | int | 0-255 | Composante bleue RGB |
| `enabled` | bool | true/false | Activer/desactiver le segment |

> **Astuce :** `end` est **exclusif**. Pour controler les LEDs 0 a 19 (20 LEDs), utilisez `start: 0, end: 20`.

### Exemples pratiques

#### 1. Ruban divise en 3 zones colorees
```yaml
# Zone 1 : Rainbow (LEDs 0-19) - la couleur RGB est ignoree pour cet effet
{"segment_0": {"start": 0, "end": 20, "effect": 1, "speed": 100, "r": 0, "g": 0, "b": 0, "enabled": true}}

# Zone 2 : Feu orange (LEDs 20-39)
{"segment_1": {"start": 20, "end": 40, "effect": 4, "speed": 180, "r": 255, "g": 100, "b": 0, "enabled": true}}

# Zone 3 : Bleu breathing (LEDs 40-59)
{"segment_2": {"start": 40, "end": 60, "effect": 6, "speed": 60, "r": 0, "g": 100, "b": 255, "enabled": true}}
```

#### 2. Effet de "barre de progression"
```yaml
# Segment 0 : Vert fixe (progres complet)
{"segment_0": {"start": 0, "end": 30, "effect": 0, "speed": 128, "r": 0, "g": 255, "b": 0, "enabled": true}}

# Segment 1 : Meteor orange (en progression)
{"segment_1": {"start": 30, "end": 35, "effect": 5, "speed": 255, "r": 255, "g": 150, "b": 0, "enabled": true}}

# Segment 2 : Reste du ruban eteint
{"segment_2": {"start": 35, "end": 60, "effect": 0, "speed": 128, "r": 0, "g": 0, "b": 0, "enabled": true}}
```

#### 3. Effet ambiance TV (backlight)
```yaml
# Haut : Rainbow lent
{"segment_0": {"start": 0, "end": 15, "effect": 1, "speed": 50, "r": 255, "g": 255, "b": 255, "enabled": true}}

# Cotes : Twinkle bleu
{"segment_1": {"start": 15, "end": 30, "effect": 3, "speed": 120, "r": 0, "g": 50, "b": 255, "enabled": true}}
{"segment_2": {"start": 30, "end": 45, "effect": 3, "speed": 120, "r": 0, "g": 50, "b": 255, "enabled": true}}

# Bas : Breathing violet
{"segment_3": {"start": 45, "end": 60, "effect": 6, "speed": 80, "r": 150, "g": 0, "b": 255, "enabled": true}}
```

#### 4. Desactiver tous les segments
```yaml
{"segment_0": {"enabled": false}}
{"segment_1": {"enabled": false}}
{"segment_2": {"enabled": false}}
{"segment_3": {"enabled": false}}
```

> **Note :** Apres desactivation des segments, vous pouvez reactiver les effets globaux via l'entite `effect`.

### Automation Home Assistant (exemple)

**Activer segments au coucher du soleil :**
```yaml
automation:
  - alias: "LED Segments Soir"
    trigger:
      - platform: sun
        event: sunset
    action:
      - service: mqtt.publish
        data:
          topic: zigbee2mqtt/ruban_salon/set
          payload: >
            {"segment_0": {"start": 0, "end": 30, "effect": 6, "speed": 50, "r": 255, "g": 100, "b": 0, "enabled": true}}
      - service: mqtt.publish
        data:
          topic: zigbee2mqtt/ruban_salon/set
          payload: >
            {"segment_1": {"start": 30, "end": 60, "effect": 4, "speed": 80, "r": 255, "g": 50, "b": 0, "enabled": true}}
```

### Limitations

- **Maximum 4 segments** actifs simultanement
- Les segments peuvent **se chevaucher** (le dernier defini a la priorite)
- La configuration est **volatile** : elle ne persiste pas au reboot (sauf si sauvegardee dans NVS - a implementer)
- Les segments desactivent automatiquement l'effet global

---

## Configuration

```c
// esp-idf/ws2812/main/main.c
#define LED_STRIP_GPIO      5    // GPIO Data
#define LED_STRIP_LENGTH    60   // Nombre de LEDs
```

---

## Converter Zigbee2MQTT

1. Zigbee2MQTT ? Settings ? External converters ? Add
2. Coller le contenu de `WS2812_Light.mjs`
3. Sauvegarder et redemarrer Z2M
4. Re-pairer l'appareil

---

## Structure

```
??? WS2812_Light.mjs      # Converter Z2M
??? esp-idf/ws2812/main/
?   ??? main.c            # Code principal + NVS
?   ??? main.h            # Config Zigbee
?   ??? effects.c         # Systeme d'effets
?   ??? effects.h         # Definitions effets
??? README.md
```

---

## Licence

MIT License