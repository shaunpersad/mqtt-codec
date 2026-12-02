#include "fuzz_support.h"

#include <string.h>

/* clang-format off */
static const mqtt_byte CONNECT_V5_SCRAM[] = { 0x10, 0x16, 0x00, 0x04, 'M', 'Q', 'T', 'T', 0x05, 0x02, 0x00, 0x3c, 0x08,
  0x15, 0x00, 0x05, 'S', 'C', 'R', 'A', 'M', 0x00, 0x01, 'c' };
static const mqtt_byte CONNECT_V5[] = { 0x10, 0x0e, 0x00, 0x04, 'M', 'Q', 'T', 'T', 0x05, 0x02, 0x00, 0x3c, 0x00,
  0x00, 0x01, 'c' };
static const mqtt_byte CONNECT_V311[] = { 0x10, 0x0d, 0x00, 0x04, 'M', 'Q', 'T', 'T', 0x04, 0x02, 0x00, 0x3c, 0x00,
  0x01, 'c' };
static const mqtt_byte CONNACK_V5[] = { 0x20, 0x03, 0x00, 0x00, 0x00 };
static const mqtt_byte CONNACK_V311[] = { 0x20, 0x02, 0x00, 0x00 };
/* clang-format on */

static void setup_decode(mqtt_codec *codec, const mqtt_byte *bytes, size_t length) {
  FUZZ_CHECK(mqtt_codec_decode(codec, bytes, length) == MQTT_RESULT_DONE);
}

static void setup_encode(mqtt_codec *codec, const mqtt_message *message) {
  mqtt_byte out[256];
  size_t length = 0;
  FUZZ_CHECK(mqtt_codec_encode(codec, message, out, sizeof(out), &length) == MQTT_RESULT_DONE);
}

/* The Receive Maximum and Topic Alias Maximum that a v5 endpoint announces. */
static void announce_limits(mqtt_properties *properties) {
  memset(properties, 0, sizeof(*properties));
  properties->present = MQTT_PROPERTY(MQTT_PROPERTY_IDENTIFIER_RECEIVE_MAXIMUM) |
                        MQTT_PROPERTY(MQTT_PROPERTY_IDENTIFIER_TOPIC_ALIAS_MAXIMUM);
  properties->receive_maximum = 3;
  properties->topic_alias_maximum = 5;
}

static void send_connack(mqtt_codec *codec, const mqtt_properties *properties) {
  mqtt_message message;
  memset(&message, 0, sizeof(message));
  message.type = MQTT_PACKET_TYPE_CONNACK;
  message.body.connack.properties = properties;
  setup_encode(codec, &message);
}

static void send_connect(mqtt_codec *codec, mqtt_byte version, const mqtt_properties *properties) {
  static const mqtt_byte client_identifier[] = { 'c' };
  mqtt_message message;
  memset(&message, 0, sizeof(message));
  message.type = MQTT_PACKET_TYPE_CONNECT;
  message.body.connect.protocol_version = version;
  message.body.connect.clean_start = 1;
  message.body.connect.keep_alive = 60;
  message.body.connect.properties = properties;
  message.body.connect.client_identifier.data = client_identifier;
  message.body.connect.client_identifier.length = 1;
  setup_encode(codec, &message);
}

void fuzz_prepare(mqtt_codec *codec, mqtt_codec_settings *settings, void *context, unsigned scenario) {
  mqtt_properties limits;
  int server = scenario < 4;
  announce_limits(&limits);
  mqtt_codec_init(codec, server ? MQTT_CODEC_MODE_SERVER : MQTT_CODEC_MODE_CLIENT, settings, context);
  switch (scenario % FUZZ_SCENARIOS) {
    case 0:
      break;
    case 1:
      setup_decode(codec, CONNECT_V5_SCRAM, sizeof(CONNECT_V5_SCRAM));
      break;
    case 2:
      setup_decode(codec, CONNECT_V5, sizeof(CONNECT_V5));
      send_connack(codec, &limits);
      break;
    case 3:
      setup_decode(codec, CONNECT_V311, sizeof(CONNECT_V311));
      send_connack(codec, NULL);
      break;
    case 4:
      send_connect(codec, MQTT_PROTOCOL_VERSION_5, &limits);
      break;
    case 5:
      send_connect(codec, MQTT_PROTOCOL_VERSION_3_1_1, NULL);
      break;
    case 6:
      send_connect(codec, MQTT_PROTOCOL_VERSION_5, &limits);
      setup_decode(codec, CONNACK_V5, sizeof(CONNACK_V5));
      break;
    default:
      send_connect(codec, MQTT_PROTOCOL_VERSION_3_1_1, NULL);
      setup_decode(codec, CONNACK_V311, sizeof(CONNACK_V311));
      break;
  }
}
