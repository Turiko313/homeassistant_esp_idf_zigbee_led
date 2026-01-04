// Converter Zigbee2MQTT pour ESP32-H2 WS2812 avec support des effets et segments
// Fichier a placer dans : zigbee2mqtt/data/converters/WS2812_Light.mjs

const fz = require('zigbee-herdsman-converters/converters/fromZigbee');
const tz = require('zigbee-herdsman-converters/converters/toZigbee');
const exposes = require('zigbee-herdsman-converters/lib/exposes');
const reporting = require('zigbee-herdsman-converters/lib/reporting');
const e = exposes.presets;
const ea = exposes.access;

// Helper pour encoder un segment
// config: [start:8][end:8][effect:8][speed:8]
// color:  [R:8][G:8][B:8][enabled:8]
function encodeSegmentConfig(start, end, effect, speed) {
    return ((start & 0xFF) << 24) | ((end & 0xFF) << 16) | ((effect & 0xFF) << 8) | (speed & 0xFF);
}

function encodeSegmentColor(r, g, b, enabled) {
    return ((r & 0xFF) << 24) | ((g & 0xFF) << 16) | ((b & 0xFF) << 8) | (enabled ? 1 : 0);
}

// Mapping effet ID -> nom
const effectNames = ['none', 'rainbow', 'strobe', 'twinkle', 'fire', 'meteor', 'breathing', 'colorwipe'];

// Converter fromZigbee pour les attributs custom
const fzCustom = {
    cluster: 'lightingColorCtrl',
    type: ['attributeReport', 'readResponse'],
    convert: (model, msg, publish, options, meta) => {
        const result = {};
        const data = msg.data;
        
        // Debug: afficher toutes les données reçues
        console.log('fzCustom received data:', JSON.stringify(data));
        
        // Effect (0xF000 = 61440)
        if (data['61440'] !== undefined) {
            const effectId = data['61440'];
            result.effect = effectNames[effectId] || 'none';
        }
        // Speed Rainbow (0xF001 = 61441)
        if (data['61441'] !== undefined) {
            result.speed_1_rainbow = data['61441'];
        }
        // Speed Strobe (0xF002 = 61442)
        if (data['61442'] !== undefined) {
            result.speed_2_strobe = data['61442'];
        }
        // Speed Twinkle (0xF003 = 61443)
        if (data['61443'] !== undefined) {
            result.speed_3_twinkle = data['61443'];
        }
        // Speed Fire (0xF004 = 61444)
        if (data['61444'] !== undefined) {
            result.speed_4_fire = data['61444'];
        }
        // Speed Meteor (0xF005 = 61445)
        if (data['61445'] !== undefined) {
            result.speed_5_meteor = data['61445'];
        }
        // Speed Breathing (0xF006 = 61446)
        if (data['61446'] !== undefined) {
            result.speed_6_breathing = data['61446'];
        }
        // Speed Colorwipe (0xF007 = 61447)
        if (data['61447'] !== undefined) {
            result.speed_7_colorwipe = data['61447'];
        }
        
        console.log('fzCustom result:', JSON.stringify(result));
        return result;
    },
};

const definition = {
    zigbeeModel: ['WS2812_Light'],
    model: 'WS2812_ESP32H2',
    vendor: 'Custom',
    description: 'ESP32-H2 WS2812 LED Strip Controller avec effets et segments',
    
    exposes: [
        e.light_brightness_colorxy(),
        exposes.enum('effect', ea.STATE_SET, ['none', 'rainbow', 'strobe', 'twinkle', 'fire', 'meteor', 'breathing', 'colorwipe']),
        // Vitesses dans l'ordre des effets (prefixees pour ordre alphabetique)
        exposes.numeric('speed_1_rainbow', ea.STATE_SET).withValueMin(1).withValueMax(255).withDescription('Vitesse effet Rainbow'),
        exposes.numeric('speed_2_strobe', ea.STATE_SET).withValueMin(1).withValueMax(255).withDescription('Vitesse effet Strobe'),
        exposes.numeric('speed_3_twinkle', ea.STATE_SET).withValueMin(1).withValueMax(255).withDescription('Vitesse effet Twinkle'),
        exposes.numeric('speed_4_fire', ea.STATE_SET).withValueMin(1).withValueMax(255).withDescription('Vitesse effet Fire'),
        exposes.numeric('speed_5_meteor', ea.STATE_SET).withValueMin(1).withValueMax(255).withDescription('Vitesse effet Meteor'),
        exposes.numeric('speed_6_breathing', ea.STATE_SET).withValueMin(1).withValueMax(255).withDescription('Vitesse effet Breathing'),
        exposes.numeric('speed_7_colorwipe', ea.STATE_SET).withValueMin(1).withValueMax(255).withDescription('Vitesse effet Colorwipe'),
        // Segments (format JSON: {start, end, effect, speed, r, g, b, enabled})
        exposes.text('segment_0', ea.STATE_SET).withDescription('Segment 0 config JSON'),
        exposes.text('segment_1', ea.STATE_SET).withDescription('Segment 1 config JSON'),
        exposes.text('segment_2', ea.STATE_SET).withDescription('Segment 2 config JSON'),
        exposes.text('segment_3', ea.STATE_SET).withDescription('Segment 3 config JSON'),
    ],
    
    fromZigbee: [
        fz.on_off,
        fz.brightness,
        fz.color_colortemp,
        fzCustom,
    ],
    
    toZigbee: [
        tz.light_onoff_brightness,
        tz.light_color,
        {
            key: ['effect'],
            convertSet: async (entity, key, value, meta) => {
                const effects = {
                    'none': 0, 'rainbow': 1, 'strobe': 2, 'twinkle': 3,
                    'fire': 4, 'meteor': 5, 'breathing': 6, 'colorwipe': 7,
                };
                const effectId = effects[value.toLowerCase()] || 0;
                await entity.write('lightingColorCtrl', {
                    '61440': {value: effectId, type: 0x20},
                }, {manufacturerCode: 0x1234});
                return {state: {effect: value}};
            },
        },
        {
            key: ['speed_1_rainbow'],
            convertSet: async (entity, key, value, meta) => {
                const speed = Math.max(1, Math.min(255, value));
                await entity.write('lightingColorCtrl', {'61441': {value: speed, type: 0x20}}, {manufacturerCode: 0x1234});
                return {state: {speed_1_rainbow: speed}};
            },
        },
        {
            key: ['speed_2_strobe'],
            convertSet: async (entity, key, value, meta) => {
                const speed = Math.max(1, Math.min(255, value));
                await entity.write('lightingColorCtrl', {'61442': {value: speed, type: 0x20}}, {manufacturerCode: 0x1234});
                return {state: {speed_2_strobe: speed}};
            },
        },
        {
            key: ['speed_3_twinkle'],
            convertSet: async (entity, key, value, meta) => {
                const speed = Math.max(1, Math.min(255, value));
                await entity.write('lightingColorCtrl', {'61443': {value: speed, type: 0x20}}, {manufacturerCode: 0x1234});
                return {state: {speed_3_twinkle: speed}};
            },
        },
        {
            key: ['speed_4_fire'],
            convertSet: async (entity, key, value, meta) => {
                const speed = Math.max(1, Math.min(255, value));
                await entity.write('lightingColorCtrl', {'61444': {value: speed, type: 0x20}}, {manufacturerCode: 0x1234});
                return {state: {speed_4_fire: speed}};
            },
        },
        {
            key: ['speed_5_meteor'],
            convertSet: async (entity, key, value, meta) => {
                const speed = Math.max(1, Math.min(255, value));
                await entity.write('lightingColorCtrl', {'61445': {value: speed, type: 0x20}}, {manufacturerCode: 0x1234});
                return {state: {speed_5_meteor: speed}};
            },
        },
        {
            key: ['speed_6_breathing'],
            convertSet: async (entity, key, value, meta) => {
                const speed = Math.max(1, Math.min(255, value));
                await entity.write('lightingColorCtrl', {'61446': {value: speed, type: 0x20}}, {manufacturerCode: 0x1234});
                return {state: {speed_6_breathing: speed}};
            },
        },
        {
            key: ['speed_7_colorwipe'],
            convertSet: async (entity, key, value, meta) => {
                const speed = Math.max(1, Math.min(255, value));
                await entity.write('lightingColorCtrl', {'61447': {value: speed, type: 0x20}}, {manufacturerCode: 0x1234});
                return {state: {speed_7_colorwipe: speed}};
            },
        },
        // Segments (JSON format: {"start":0,"end":20,"effect":1,"speed":128,"r":255,"g":0,"b":0,"enabled":true})
        {
            key: ['segment_0'],
            convertSet: async (entity, key, value, meta) => {
                const seg = typeof value === 'string' ? JSON.parse(value) : value;
                const config = encodeSegmentConfig(seg.start || 0, seg.end || 0, seg.effect || 0, seg.speed || 128);
                const color = encodeSegmentColor(seg.r || 255, seg.g || 255, seg.b || 255, seg.enabled !== false);
                await entity.write('lightingColorCtrl', {'61456': {value: config, type: 0x23}}, {manufacturerCode: 0x1234});
                await entity.write('lightingColorCtrl', {'61457': {value: color, type: 0x23}}, {manufacturerCode: 0x1234});
                return {state: {segment_0: JSON.stringify(seg)}};
            },
        },
        {
            key: ['segment_1'],
            convertSet: async (entity, key, value, meta) => {
                const seg = typeof value === 'string' ? JSON.parse(value) : value;
                const config = encodeSegmentConfig(seg.start || 0, seg.end || 0, seg.effect || 0, seg.speed || 128);
                const color = encodeSegmentColor(seg.r || 255, seg.g || 255, seg.b || 255, seg.enabled !== false);
                await entity.write('lightingColorCtrl', {'61458': {value: config, type: 0x23}}, {manufacturerCode: 0x1234});
                await entity.write('lightingColorCtrl', {'61459': {value: color, type: 0x23}}, {manufacturerCode: 0x1234});
                return {state: {segment_1: JSON.stringify(seg)}};
            },
        },
        {
            key: ['segment_2'],
            convertSet: async (entity, key, value, meta) => {
                const seg = typeof value === 'string' ? JSON.parse(value) : value;
                const config = encodeSegmentConfig(seg.start || 0, seg.end || 0, seg.effect || 0, seg.speed || 128);
                const color = encodeSegmentColor(seg.r || 255, seg.g || 255, seg.b || 255, seg.enabled !== false);
                await entity.write('lightingColorCtrl', {'61460': {value: config, type: 0x23}}, {manufacturerCode: 0x1234});
                await entity.write('lightingColorCtrl', {'61461': {value: color, type: 0x23}}, {manufacturerCode: 0x1234});
                return {state: {segment_2: JSON.stringify(seg)}}
            },
        },
        {
            key: ['segment_3'],
            convertSet: async (entity, key, value, meta) => {
                const seg = typeof value === 'string' ? JSON.parse(value) : value;
                const config = encodeSegmentConfig(seg.start || 0, seg.end || 0, seg.effect || 0, seg.speed || 128);
                const color = encodeSegmentColor(seg.r || 255, seg.g || 255, seg.b || 255, seg.enabled !== false);
                await entity.write('lightingColorCtrl', {'61462': {value: config, type: 0x23}}, {manufacturerCode: 0x1234});
                await entity.write('lightingColorCtrl', {'61463': {value: color, type: 0x23}}, {manufacturerCode: 0x1234});
                return {state: {segment_3: JSON.stringify(seg)}}
            },
        },
    ],
    
    configure: async (device, coordinatorEndpoint, logger) => {
        const endpoint = device.getEndpoint(10);
        await reporting.bind(endpoint, coordinatorEndpoint, ['genOnOff', 'genLevelCtrl', 'lightingColorCtrl']);
        await reporting.onOff(endpoint);
        await reporting.brightness(endpoint);
        
        // Lire les attributs custom au demarrage pour synchroniser l'etat
        const manufacturerOptions = {manufacturerCode: 0x1234};
        const delay = (ms) => new Promise(resolve => setTimeout(resolve, ms));
        
        // Lire tous les attributs en une seule requete
        try {
            const result = await endpoint.read('lightingColorCtrl', 
                [0xF000, 0xF001, 0xF002, 0xF003, 0xF004, 0xF005, 0xF006, 0xF007], 
                manufacturerOptions);
            console.log('Read all custom attributes:', JSON.stringify(result));
        } catch (e) {
            console.log('Error reading all attributes, trying one by one:', e.message);
            // Fallback: lecture un par un
            for (let attr = 0xF000; attr <= 0xF007; attr++) {
                try {
                    await delay(200);
                    const result = await endpoint.read('lightingColorCtrl', [attr], manufacturerOptions);
                    console.log(`Read 0x${attr.toString(16)}:`, JSON.stringify(result));
                } catch (e2) {
                    console.log(`Failed to read 0x${attr.toString(16)}:`, e2.message);
                }
            }
        }
    },
};

module.exports = definition;
