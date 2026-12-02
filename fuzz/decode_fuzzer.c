/**
 * Feeds arbitrary bytes to the decoder, from one of several connection states.
 *
 * The first input byte picks the state and the settings. The second picks how to split the rest into calls. The
 * target decodes the rest twice: in one call, and in split calls. It aborts when the two runs disagree, or when the
 * decoder breaks its contract:
 * - The result is DONE, ERROR, or CLOSE_CONNECTION.
 * - DONE consumes every byte. ERROR and CLOSE_CONNECTION stop the decoder for good.
 * - ERROR sets a Reason Code of 0x80 or more, and closes the connection.
 * - After ERROR, mqtt_codec_error_reply builds the reply that the state calls for, and the encoder accepts it.
 * - Each chunk points inside the input, and the chunks of a field add up to its total length.
 */

#include "fuzz_support.h"

#include <stdlib.h>
#include <string.h>

/*
 * Each seed is one config byte, one split byte, then packets. The low 3 bits of the config byte pick the scenario
 * that fuzz_prepare describes.
 */
const char *const FUZZ_SEEDS[] = {
  /* New server: a v5 CONNECT with a Will, properties, User Name, and Password. */
  "00 03 10 2f 00 04 4d 51 54 54 05 ce 00 3c 0a 11 00 00 00 0a 21 00 0a 17 01 00 01 63 07 01 01 02 00 00 00 05 "
  "00 01 77 00 03 61 62 63 00 01 75 00 02 70 77",
  /* New server: a v3.1.1 CONNECT with a Will, then a PINGREQ. */
  "00 05 10 1c 00 04 4d 51 54 54 04 ee 00 3c 00 01 63 00 03 61 2f 62 00 02 68 69 00 01 75 00 01 70 c0 00",
  /* New server: a CONNECT with a bad protocol level. */
  "00 01 10 0d 00 04 4d 51 54 54 03 02 00 3c 00 01 63",
  /* v5 server during enhanced authentication: AUTH 0x18 with the method. */
  "01 02 f0 0a 18 08 15 00 05 53 43 52 41 4d",
  /* Connected v5 server: PUBLISH QoS 1 with a Topic Alias, PUBREL, SUBSCRIBE, UNSUBSCRIBE, PINGREQ, DISCONNECT. */
  "02 04 32 0a 00 01 74 00 01 03 23 00 01 78 62 02 00 01 82 09 00 01 00 00 03 61 2f 23 01 a2 06 00 01 00 00 01 61 "
  "c0 00 e0 00",
  /* Connected v5 server: a Shared Subscription, a QoS 2 PUBLISH with a Payload Format Indicator, a DISCONNECT 0x04. */
  "02 07 82 12 00 02 00 00 0c 24 73 68 61 72 65 2f 67 2f 61 2f 2b 02 34 0b 00 01 61 00 02 02 01 01 68 69 21 "
  "e0 02 04 00",
  /* Connected v3.1.1 server. */
  "03 03 30 04 00 01 74 78 82 06 00 01 00 01 61 00 a2 05 00 01 00 01 61 c0 00 e0 00",
  /* v5 client after CONNECT: a CONNACK with properties. */
  "04 02 20 0b 00 00 08 21 00 0a 22 00 05 24 01",
  /* v5 client after CONNECT: a refusing CONNACK. */
  "04 01 20 03 00 87 00",
  /* v3.1.1 client after CONNECT. */
  "05 01 20 02 01 00",
  /* Connected v5 client: SUBACK, UNSUBACK, PUBLISH, PUBACK, PINGRESP, DISCONNECT from the server. */
  "06 05 90 05 00 01 00 00 01 b0 04 00 01 00 00 30 05 00 01 74 00 78 40 02 00 01 d0 00 e0 02 8b 00",
  /* Connected v3.1.1 client. */
  "07 02 90 03 00 01 00 b0 02 00 01 30 04 00 01 74 78 d0 00",
};

const size_t FUZZ_SEED_COUNT = sizeof(FUZZ_SEEDS) / sizeof(FUZZ_SEEDS[0]);

typedef struct {
  uint64_t hash;
  uint64_t field_hash; /* A field goes into `hash` only when it is complete, as an error can cut it short. */
  const mqtt_byte *input;
  size_t input_length;
  size_t field_total;
  size_t field_sum;
  int in_field;
} probe;

static probe *probe_of(mqtt_codec *codec) {
  return (probe *)codec->context;
}

static uint64_t fnv(uint64_t hash, uint64_t value) {
  return (hash ^ value) * 0x100000001b3u;
}

static void mix(probe *p, uint64_t value) {
  p->hash = fnv(p->hash, value);
}

static mqtt_result on_event(mqtt_codec *codec) {
  mix(probe_of(codec), 1000u + codec->decoder.packet.header.type);
  return MQTT_RESULT_DONE;
}

static mqtt_result on_number(mqtt_codec *codec, mqtt_int4 value) {
  mix(probe_of(codec), value);
  return MQTT_RESULT_DONE;
}

static mqtt_result on_byte(mqtt_codec *codec, mqtt_byte value) {
  return on_number(codec, value);
}

static mqtt_result on_int2(mqtt_codec *codec, mqtt_int2 value) {
  return on_number(codec, value);
}

static mqtt_result on_options(mqtt_codec *codec, mqtt_subscription_options o) {
  return on_number(codec, o.qos | (o.no_local << 2u) | (o.retain_as_published << 3u) | (o.retain_handling << 4u));
}

/* Checks the chunk rules, then hashes the bytes so that split runs can be compared with whole runs. */
static mqtt_result on_chunk(mqtt_codec *codec, const mqtt_byte *at, size_t length, size_t total) {
  probe *p = probe_of(codec);
  size_t i;
  if (total == 0) {
    FUZZ_CHECK(at == NULL && length == 0 && !p->in_field);
    mix(p, 0xF1E1Du);
    return MQTT_RESULT_DONE;
  }
  FUZZ_CHECK(length > 0 && at != NULL);
  /* The setup in fuzz_prepare decodes its own bytes before `input` is set. */
  FUZZ_CHECK(p->input == NULL || (at >= p->input && at + length <= p->input + p->input_length));
  if (!p->in_field) {
    p->in_field = 1;
    p->field_total = total;
    p->field_sum = 0;
    p->field_hash = fnv(0xcbf29ce484222325u, total);
  }
  FUZZ_CHECK(total == p->field_total);
  p->field_sum += length;
  FUZZ_CHECK(p->field_sum <= total);
  for (i = 0; i < length; i++) {
    p->field_hash = fnv(p->field_hash, at[i]);
  }
  if (p->field_sum == total) {
    p->in_field = 0;
    mix(p, p->field_hash);
  }
  return MQTT_RESULT_DONE;
}

static mqtt_result on_string(mqtt_codec *codec, const mqtt_byte *at, mqtt_int2 length, mqtt_int2 total) {
  return on_chunk(codec, at, length, total);
}

static void install(mqtt_codec_settings *s) {
  s->on_property_payload_format_indicator = on_byte;
  s->on_property_message_expiry_interval = on_number;
  s->on_property_content_type = on_string;
  s->on_property_response_topic = on_string;
  s->on_property_correlation_data = on_string;
  s->on_property_subscription_identifier = on_number;
  s->on_property_session_expiry_interval = on_number;
  s->on_property_assigned_client_identifier = on_string;
  s->on_property_server_keep_alive = on_int2;
  s->on_property_authentication_method = on_string;
  s->on_property_authentication_data = on_string;
  s->on_property_request_problem_information = on_byte;
  s->on_property_will_delay_interval = on_number;
  s->on_property_request_response_information = on_byte;
  s->on_property_response_information = on_string;
  s->on_property_server_reference = on_string;
  s->on_property_reason_string = on_string;
  s->on_property_receive_maximum = on_int2;
  s->on_property_topic_alias_maximum = on_int2;
  s->on_property_topic_alias = on_int2;
  s->on_property_maximum_qos = on_byte;
  s->on_property_retain_available = on_byte;
  s->on_property_user_property_name = on_string;
  s->on_property_user_property_value = on_string;
  s->on_property_maximum_packet_size = on_number;
  s->on_property_wildcard_subscription_available = on_byte;
  s->on_property_subscription_identifier_available = on_byte;
  s->on_property_shared_subscription_available = on_byte;
  s->on_connect_begin = on_event;
  s->on_connect_properties_begin = on_number;
  s->on_connect_client_identifier = on_string;
  s->on_connect_will_properties_begin = on_number;
  s->on_connect_will_topic = on_string;
  s->on_connect_will_payload = on_string;
  s->on_connect_username = on_string;
  s->on_connect_password = on_string;
  s->on_connect_end = on_event;
  s->on_connack_begin = on_event;
  s->on_connack_properties_begin = on_number;
  s->on_connack_end = on_event;
  s->on_publish_begin = on_event;
  s->on_publish_topic_name = on_string;
  s->on_publish_properties_begin = on_number;
  s->on_publish_payload = on_chunk;
  s->on_publish_end = on_event;
  s->on_puback_begin = on_event;
  s->on_puback_properties_begin = on_number;
  s->on_puback_end = on_event;
  s->on_pubrec_begin = on_event;
  s->on_pubrec_properties_begin = on_number;
  s->on_pubrec_end = on_event;
  s->on_pubrel_begin = on_event;
  s->on_pubrel_properties_begin = on_number;
  s->on_pubrel_end = on_event;
  s->on_pubcomp_begin = on_event;
  s->on_pubcomp_properties_begin = on_number;
  s->on_pubcomp_end = on_event;
  s->on_subscribe_begin = on_event;
  s->on_subscribe_properties_begin = on_number;
  s->on_subscribe_topic_filter = on_string;
  s->on_subscribe_subscription_options = on_options;
  s->on_subscribe_end = on_event;
  s->on_suback_begin = on_event;
  s->on_suback_properties_begin = on_number;
  s->on_suback_reason_code = on_byte;
  s->on_suback_end = on_event;
  s->on_unsubscribe_begin = on_event;
  s->on_unsubscribe_properties_begin = on_number;
  s->on_unsubscribe_topic_filter = on_string;
  s->on_unsubscribe_end = on_event;
  s->on_unsuback_begin = on_event;
  s->on_unsuback_properties_begin = on_number;
  s->on_unsuback_reason_code = on_byte;
  s->on_unsuback_end = on_event;
  s->on_pingreq = on_event;
  s->on_pingresp = on_event;
  s->on_disconnect_begin = on_event;
  s->on_disconnect_properties_begin = on_number;
  s->on_disconnect_end = on_event;
  s->on_auth_begin = on_event;
  s->on_auth_properties_begin = on_number;
  s->on_auth_end = on_event;
}

typedef struct {
  mqtt_result result;
  mqtt_reason_code reason_code;
  size_t consumed;
  uint64_t hash;
  mqtt_codec_connection_state state;
} outcome;

/*
 * Checks the reply that mqtt_codec_error_reply builds: its packet type follows from the state before the error and
 * the Reason Code, it fits the peer's Maximum Packet Size, the encoder accepts it, and nothing can follow it.
 */
static void check_error_reply(mqtt_codec *codec, mqtt_codec_connection_state before) {
  mqtt_message message;
  mqtt_byte out[512];
  size_t length = 0;
  int v5 = codec->protocol_version == MQTT_PROTOCOL_VERSION_5;
  mqtt_reason_code reason_code = codec->decoder.reason_code;
  int before_connack = codec->mode == MQTT_CODEC_MODE_SERVER &&
                       (before == MQTT_CODEC_CONNECTION_STATE_NEW || before == MQTT_CODEC_CONNECTION_STATE_CONNECTING);
  /* No callback here fails, so an MQTT 3.1.1 CONNACK exists only for the errors that have a return code. */
  int connack = before_connack && (v5 || reason_code == MQTT_REASON_CODE_UNSUPPORTED_PROTOCOL_VERSION ||
                                      reason_code == MQTT_REASON_CODE_CLIENT_IDENTIFIER_NOT_VALID);
  int disconnect = !before_connack && v5 && before != MQTT_CODEC_CONNECTION_STATE_NEW;
  /* 20 03 00 rc 00, 20 02 00 rc, or e0 01 rc. */
  size_t size = connack ? (v5 ? 5u : 4u) : 3u;
  int fits = size <= codec->peer_limits.maximum_packet_size;
  int reply = mqtt_codec_error_reply(codec, &message);
  FUZZ_CHECK(reply == ((connack || disconnect) && fits));
  if (reply) {
    mqtt_result result;
    FUZZ_CHECK(message.type == (connack ? MQTT_PACKET_TYPE_CONNACK : MQTT_PACKET_TYPE_DISCONNECT));
    result = mqtt_codec_encode(codec, &message, out, sizeof(out), &length);
    if (result != MQTT_RESULT_DONE) {
      fprintf(stderr,
          "error reply for 0x%02x refused with 0x%02x: %.*s\n",
          (unsigned)codec->decoder.reason_code,
          (unsigned)codec->encoder.reason_code,
          (int)codec->encoder.reason_string.length,
          (const char *)codec->encoder.reason_string.data);
    }
    FUZZ_CHECK(result == MQTT_RESULT_DONE);
    FUZZ_CHECK(length == size);
  }
  memset(&message, 0, sizeof(message));
  message.type = MQTT_PACKET_TYPE_DISCONNECT;
  message.body.disconnect.reason_code = MQTT_REASON_CODE_UNSPECIFIED_ERROR;
  FUZZ_CHECK(mqtt_codec_encode(codec, &message, out, sizeof(out), &length) == MQTT_RESULT_ERROR);
}

/* Decodes `data` in calls of `step` bytes, or in one call when `step` is 0. */
static outcome run(uint8_t config, const mqtt_byte *data, size_t length, size_t step) {
  mqtt_codec_settings settings;
  mqtt_codec codec;
  probe p;
  outcome o;
  size_t offset = 0;
  memset(&p, 0, sizeof(p));
  mqtt_codec_settings_init(&settings);
  install(&settings);
  settings.reject_utf8_control_characters = (config >> 3u) & 1u;
  settings.validate_utf8_payloads = (config >> 4u) & 1u;
  if (config & 0x20u) {
    settings.maximum_packet_size = 64;
  }
  fuzz_prepare(&codec, &settings, &p, config & 7u);
  p.hash = 0xcbf29ce484222325u;
  memset(&o, 0, sizeof(o));
  o.result = MQTT_RESULT_DONE;
  while (offset < length || (offset == 0 && length == 0)) {
    size_t size = step == 0 || length - offset < step ? length - offset : step;
    mqtt_result result;
    mqtt_codec_connection_state before = codec.connection_state;
    p.input = data + offset;
    p.input_length = size;
    result = mqtt_codec_decode(&codec, data + offset, size);
    FUZZ_CHECK(result == MQTT_RESULT_DONE || result == MQTT_RESULT_ERROR || result == MQTT_RESULT_CLOSE_CONNECTION);
    FUZZ_CHECK(codec.decoder.data_parsed <= size);
    o.consumed += codec.decoder.data_parsed;
    if (result == MQTT_RESULT_DONE) {
      FUZZ_CHECK(codec.decoder.data_parsed == size);
      offset += size;
      if (length == 0) {
        break;
      }
      continue;
    }
    FUZZ_CHECK(codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
    if (result == MQTT_RESULT_ERROR) {
      FUZZ_CHECK(codec.decoder.reason_code >= MQTT_REASON_CODE_UNSPECIFIED_ERROR);
      FUZZ_CHECK(codec.decoder.reason_string.data != NULL);
    }
    /* The decoder stays stopped. */
    FUZZ_CHECK(mqtt_codec_decode(&codec, data, length) == result);
    FUZZ_CHECK(codec.decoder.data_parsed == 0);
    o.result = result;
    o.reason_code = codec.decoder.reason_code;
    if (result == MQTT_RESULT_ERROR) {
      check_error_reply(&codec, before);
    }
    break;
  }
  o.hash = p.hash;
  o.state = codec.connection_state;
  return o;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  outcome whole;
  outcome split;
  size_t step;
  if (size < 2) {
    return 0;
  }
  step = 1u + data[1] % 17u;
  whole = run(data[0], data + 2, size - 2, 0);
  split = run(data[0], data + 2, size - 2, step);
  FUZZ_CHECK(whole.result == split.result);
  FUZZ_CHECK(whole.consumed == split.consumed);
  FUZZ_CHECK(whole.hash == split.hash);
  FUZZ_CHECK(whole.state == split.state);
  if (whole.result == MQTT_RESULT_ERROR) {
    FUZZ_CHECK(whole.reason_code == split.reason_code);
  }
  return 0;
}
