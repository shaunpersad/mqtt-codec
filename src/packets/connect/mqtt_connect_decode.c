#include "mqtt_connect_decode.h"

#include "../../_shared/mqtt_callbacks.h"
#include "../../_shared/mqtt_decode_error.h"
#include "../../_shared/mqtt_header_decode.h"
#include "../../_shared/mqtt_properties_emit.h"
#include "../../types/binary/mqtt_binary_decode.h"
#include "../../types/int2/mqtt_int2_decode.h"
#include "../../types/intv/mqtt_intv_decode.h"
#include "../../types/utf8_string/mqtt_utf8_string_decode.h"

static const char protocol[4] = { 'M', 'Q', 'T', 'T' };
static const uint64_t FLAG = 1u;
static const mqtt_byte ONE_BIT_MASK = 0x1u;
static const mqtt_byte TWO_BIT_MASK = 0x3u;
static const uint64_t connect_allowed_properties =
    (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_SESSION_EXPIRY_INTERVAL) |
    (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_METHOD) |
    (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_AUTHENTICATION_DATA) |
    (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_REQUEST_PROBLEM_INFORMATION) |
    (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_REQUEST_RESPONSE_INFORMATION) |
    (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_RECEIVE_MAXIMUM) |
    (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_TOPIC_ALIAS_MAXIMUM) |
    (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_USER_PROPERTY) |
    (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_MAXIMUM_PACKET_SIZE);

static const uint64_t connect_allowed_will_properties =
    (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_PAYLOAD_FORMAT_INDICATOR) |
    (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_MESSAGE_EXPIRY_INTERVAL) |
    (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_CONTENT_TYPE) |
    (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_RESPONSE_TOPIC) |
    (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_CORRELATION_DATA) |
    (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_WILL_DELAY_INTERVAL) |
    (FLAG << (uint64_t)MQTT_PROPERTY_IDENTIFIER_USER_PROPERTY);

static const char *reason_unsupported_protocol_name = "Unsupported protocol name found.";
static const char *reason_unsupported_protocol_version = "Unsupported protocol version found.";
static const char *reason_reserved_flag_set = "Reserved flag set.";
static const char *reason_invalid_will_flags = "Invalid will flags found.";
static const char *reason_invalid_keep_alive = "Could not decode keep alive value.";

mqtt_result mqtt_connect_decode_protocol_name(mqtt_codec *codec, mqtt_byte byte) {
  if (protocol[codec->decoder.binary_length++] != byte) {
    return mqtt_decode_error(codec, reason_unsupported_protocol_name, MQTT_REASON_CODE_UNSUPPORTED_PROTOCOL_VERSION);
  }
  if (codec->decoder.binary_length == 4) {
    codec->decoder.state = mqtt_connect_decode_protocol_version;
    codec->decoder.binary_length = 0;
    return MQTT_RESULT_DONE;
  }
  return MQTT_RESULT_IGNORE;
}

mqtt_result mqtt_connect_decode_protocol_version(mqtt_codec *codec, mqtt_byte byte) {
  if (byte != 5 && byte != 4) {
    return mqtt_decode_error(codec, reason_unsupported_protocol_version, MQTT_REASON_CODE_UNSUPPORTED_PROTOCOL_VERSION);
  }
  codec->decoder.packet.body.connect.protocol_version = byte;
  codec->protocol_version = byte;
  codec->decoder.state = mqtt_connect_decode_flags;
  return MQTT_RESULT_DONE;
}

mqtt_result mqtt_connect_decode_flags(mqtt_codec *codec, mqtt_byte byte) {
  if ((byte & 0x1u) != 0) {
    return mqtt_decode_error(codec, reason_reserved_flag_set, MQTT_REASON_CODE_MALFORMED_PACKET);
  }
  codec->decoder.packet.body.connect.flags.clean = (byte >> 1) & ONE_BIT_MASK;       // 10
  codec->decoder.packet.body.connect.flags.will = (byte >> 2) & ONE_BIT_MASK;        // 100
  codec->decoder.packet.body.connect.flags.will_qos = (byte >> 3) & TWO_BIT_MASK;    // 11000
  codec->decoder.packet.body.connect.flags.will_retain = (byte >> 5) & ONE_BIT_MASK; // 100000
  codec->decoder.packet.body.connect.flags.password = (byte >> 6) & ONE_BIT_MASK;    // 1000000
  codec->decoder.packet.body.connect.flags.username = (byte >> 7) & ONE_BIT_MASK;    // 10000000
  if ((codec->decoder.packet.body.connect.flags.will == 0u &&
          (codec->decoder.packet.body.connect.flags.will_qos != 0u ||
              codec->decoder.packet.body.connect.flags.will_retain != 0u)) ||
      codec->decoder.packet.body.connect.flags.will_qos == 3u) {
    return mqtt_decode_error(codec, reason_invalid_will_flags, MQTT_REASON_CODE_PROTOCOL_ERROR);
  }
  codec->decoder.state = mqtt_connect_decode_keep_alive;
  return MQTT_RESULT_DONE;
}

mqtt_result mqtt_connect_decode_keep_alive(mqtt_codec *codec, mqtt_byte byte) {
  mqtt_result result = mqtt_int2_decode(byte, &codec->decoder.int2_value, &codec->decoder.int2_length);
  switch (result) {
    case MQTT_RESULT_DONE:
      codec->decoder.packet.body.connect.keep_alive = codec->decoder.int2_value;
      if (codec->protocol_version == 5) {
        codec->decoder.state = mqtt_connect_decode_properties_length;
      } else {
        codec->decoder.state = mqtt_connect_decode_client_identifier;
      }
      result = mqtt_callback(codec->settings->on_connect_begin, codec);
      break;
    case MQTT_RESULT_ERROR:
      return mqtt_decode_error(codec, reason_invalid_keep_alive, MQTT_REASON_CODE_MALFORMED_PACKET);
    default:
      break;
  }
  return result;
}

mqtt_result mqtt_connect_decode_properties_length(mqtt_codec *codec, mqtt_byte byte) {
  mqtt_result result =
      mqtt_intv_emit(codec, byte, codec->settings->on_connect_properties_begin, MQTT_INTV_TYPE_PROPERTIES_LENGTH);
  if (result == MQTT_RESULT_DONE) {
    codec->decoder.properties_length = codec->decoder.intv_value;
    if (codec->decoder.properties_length > 0) {
      codec->decoder.allowed_properties = connect_allowed_properties;
      codec->decoder.state = mqtt_connect_decode_properties;
    } else {
      codec->decoder.state = mqtt_connect_decode_client_identifier;
    }
  }
  return result;
}

mqtt_result mqtt_connect_decode_properties(mqtt_codec *codec, mqtt_byte byte) {
  mqtt_result result = mqtt_properties_emit(codec, byte);
  if (result == MQTT_RESULT_DONE) {
    codec->decoder.state = mqtt_connect_decode_client_identifier;
  }
  return result;
}

mqtt_result mqtt_connect_decode_client_identifier(mqtt_codec *codec, mqtt_byte byte) {
  mqtt_result result = mqtt_utf8_string_emit(
      codec, byte, codec->settings->on_connect_payload_client_identifier, MQTT_UTF8_STRING_TYPE_ANY);
  if (result == MQTT_RESULT_DONE) {
    if (codec->decoder.packet.body.connect.flags.will) {
      if (codec->protocol_version == 5) {
        codec->decoder.state = mqtt_connect_decode_will_properties_length;
      } else {
        codec->decoder.state = mqtt_connect_decode_will_topic;
      }
    } else if (codec->decoder.packet.body.connect.flags.username) {
      codec->decoder.state = mqtt_connect_decode_username;
    } else if (codec->decoder.packet.body.connect.flags.password) {
      codec->decoder.state = mqtt_connect_decode_password;
    } else {
      codec->decoder.state = mqtt_header_decode_first_byte;
      result = mqtt_callback(codec->settings->on_connect_end, codec);
    }
  }
  return result;
}

mqtt_result mqtt_connect_decode_will_properties_length(mqtt_codec *codec, mqtt_byte byte) {
  mqtt_result result = mqtt_intv_emit(
      codec, byte, codec->settings->on_connect_payload_will_properties_begin, MQTT_INTV_TYPE_PROPERTIES_LENGTH);
  if (result == MQTT_RESULT_DONE) {
    codec->decoder.properties_length = codec->decoder.intv_value;
    if (codec->decoder.properties_length > 0) {
      codec->decoder.allowed_properties = connect_allowed_will_properties;
      codec->decoder.state = mqtt_connect_decode_will_properties;
    } else {
      codec->decoder.state = mqtt_connect_decode_will_topic;
    }
  }
  return result;
}

mqtt_result mqtt_connect_decode_will_properties(mqtt_codec *codec, mqtt_byte byte) {
  mqtt_result result = mqtt_properties_emit(codec, byte);
  if (result == MQTT_RESULT_DONE) {
    codec->decoder.state = mqtt_connect_decode_will_topic;
  }
  return result;
}

mqtt_result mqtt_connect_decode_will_topic(mqtt_codec *codec, mqtt_byte byte) {
  mqtt_result result = mqtt_utf8_string_emit(
      codec, byte, codec->settings->on_connect_payload_will_topic, MQTT_UTF8_STRING_TYPE_TOPIC_NAME);
  if (result == MQTT_RESULT_DONE) {
    codec->decoder.state = mqtt_connect_decode_will_payload;
  }
  return result;
}

mqtt_result mqtt_connect_decode_will_payload(mqtt_codec *codec, mqtt_byte byte) {
  mqtt_result result = mqtt_binary_emit(codec, byte, codec->settings->on_connect_payload_will_payload);
  if (result == MQTT_RESULT_DONE) {
    if (codec->decoder.packet.body.connect.flags.username) {
      codec->decoder.state = mqtt_connect_decode_username;
    } else if (codec->decoder.packet.body.connect.flags.password) {
      codec->decoder.state = mqtt_connect_decode_password;
    } else {
      codec->decoder.state = mqtt_header_decode_first_byte;
      result = mqtt_callback(codec->settings->on_connect_end, codec);
    }
  }
  return result;
}

mqtt_result mqtt_connect_decode_username(mqtt_codec *codec, mqtt_byte byte) {
  mqtt_result result =
      mqtt_utf8_string_emit(codec, byte, codec->settings->on_connect_payload_username, MQTT_UTF8_STRING_TYPE_ANY);
  if (result == MQTT_RESULT_DONE) {
    if (codec->decoder.packet.body.connect.flags.password) {
      codec->decoder.state = mqtt_connect_decode_password;
    } else {
      codec->decoder.state = mqtt_header_decode_first_byte;
      result = mqtt_callback(codec->settings->on_connect_end, codec);
    }
  }
  return result;
}

mqtt_result mqtt_connect_decode_password(mqtt_codec *codec, mqtt_byte byte) {
  mqtt_result result = mqtt_binary_emit(codec, byte, codec->settings->on_connect_payload_password);
  if (result == MQTT_RESULT_DONE) {
    codec->decoder.state = mqtt_header_decode_first_byte;
    result = mqtt_callback(codec->settings->on_connect_end, codec);
  }
  return result;
}