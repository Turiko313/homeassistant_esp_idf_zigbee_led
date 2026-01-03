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

const definition = {
    zigbeeModel: ['WS2812_Light'],
    model: 'WS2812_ESP32H2',
    vendor: 'Custom',
    description: 'ESP32-H2 WS2812 LED Strip Controller avec effets et segments',
    
    exposes: [
        e.light_brightness_colorxy(),
        exposes.enum('effect', ea.STATE_SET, ['none', 'rainbow', 'strobe', 'twinkle', 'fire', 'meteor', 'breathing', 'colorwipe']),
        exposes.numeric('speed_rainbow', ea.STATE_SET).withValueMin(1).withValueMax(255),
        exposes.numeric('speed_strobe', ea.STATE_SET).withValueMin(1).withValueMax(255),
        exposes.numeric('speed_twinkle', ea.STATE_SET).withValueMin(1).withValueMax(255),
        exposes.numeric('speed_fire', ea.STATE_SET).withValueMin(1).withValueMax(255),
        exposes.numeric('speed_meteor', ea.STATE_SET).withValueMin(1).withValueMax(255),
        exposes.numeric('speed_breathing', ea.STATE_SET).withValueMin(1).withValueMax(255),
        exposes.numeric('speed_colorwipe', ea.STATE_SET).withValueMin(1).withValueMax(255),
        // Segments (format JSON: {start, end, effect, speed, r, g, b, enabled})
        exposes.text('segment_0', ea.STATE_SET),
        exposes.text('segment_1', ea.STATE_SET),
        exposes.text('segment_2', ea.STATE_SET),
        exposes.text('segment_3', ea.STATE_SET),
    ],
    
    fromZigbee: [
        fz.on_off,
        fz.brightness,
        fz.color_colortemp,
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
            key: ['speed_rainbow'],
            convertSet: async (entity, key, value, meta) => {
                const speed = Math.max(1, Math.min(255, value));
                await entity.write('lightingColorCtrl', {'61441': {value: speed, type: 0x20}}, {manufacturerCode: 0x1234});
                return {state: {speed_rainbow: speed}};
            },
        },
        {
            key: ['speed_strobe'],
            convertSet: async (entity, key, value, meta) => {
                const speed = Math.max(1, Math.min(255, value));
                await entity.write('lightingColorCtrl', {'61442': {value: speed, type: 0x20}}, {manufacturerCode: 0x1234});
                return {state: {speed_strobe: speed}};
            },
        },
        {
            key: ['speed_twinkle'],
            convertSet: async (entity, key, value, meta) => {
                const speed = Math.max(1, Math.min(255, value));
                await entity.write('lightingColorCtrl', {'61443': {value: speed, type: 0x20}}, {manufacturerCode: 0x1234});
                return {state: {speed_twinkle: speed}};
            },
        },
        {
            key: ['speed_fire'],
            convertSet: async (entity, key, value, meta) => {
                const speed = Math.max(1, Math.min(255, value));
                await entity.write('lightingColorCtrl', {'61444': {value: speed, type: 0x20}}, {manufacturerCode: 0x1234});
                return {state: {speed_fire: speed}};
            },
        },
        {
            key: ['speed_meteor'],
            convertSet: async (entity, key, value, meta) => {
                const speed = Math.max(1, Math.min(255, value));
                await entity.write('lightingColorCtrl', {'61445': {value: speed, type: 0x20}}, {manufacturerCode: 0x1234});
                return {state: {speed_meteor: speed}};
            },
        },
        {
            key: ['speed_breathing'],
            convertSet: async (entity, key, value, meta) => {
                const speed = Math.max(1, Math.min(255, value));
                await entity.write('lightingColorCtrl', {'61446': {value: speed, type: 0x20}}, {manufacturerCode: 0x1234});
                return {state: {speed_breathing: speed}};
            },
        },
        {
            key: ['speed_colorwipe'],
            convertSet: async (entity, key, value, meta) => {
                const speed = Math.max(1, Math.min(255, value));
                await entity.write('lightingColorCtrl', {'61447': {value: speed, type: 0x20}}, {manufacturerCode: 0x1234});
                return {state: {speed_colorwipe: speed}};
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
    },
};

module.exports = definition;
