# Zigbee LED Strip Controller - ESP32-H2

Contrôleur Zigbee pour rubans LED WS2812 avec ESP32-H2, compatible Home Assistant et Zigbee2MQTT.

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
| Segments | 4 zones independantes |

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