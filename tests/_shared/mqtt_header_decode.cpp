#include "../../src/_shared/mqtt_header_decode.h"

#include "../../src/mqtt_codec.h"
#include "../../src/packets/connect/mqtt_connect_decode.h"
#include "../_behaves_like/behaves_like_failure.h"
#include "../_catch/catch.hpp"

TEST_CASE("mqtt_header_decode_first_byte", "[unit][shared][header][decode]") {
  mqtt_codec_settings settings;
  mqtt_codec_settings_init(&settings);
  mqtt_codec codec;
  mqtt_codec_init(&codec, &settings, nullptr);
  codec.protocol_version = 5;

  SECTION("parses the packet type correctly and moves on to the remaining length") {
    auto [byte, packet_type] = GENERATE(table<mqtt_byte, mqtt_packet_type>({
        { 0x10, MQTT_PACKET_TYPE_CONNECT },     // 00010000
        { 0x20, MQTT_PACKET_TYPE_CONNACK },     // 00100000
        { 0x30, MQTT_PACKET_TYPE_PUBLISH },     // 00110000
        { 0x40, MQTT_PACKET_TYPE_PUBACK },      // 01000000
        { 0x50, MQTT_PACKET_TYPE_PUBREC },      // 01010000
        { 0x62, MQTT_PACKET_TYPE_PUBREL },      // 01100010
        { 0x70, MQTT_PACKET_TYPE_PUBCOMP },     // 01110000
        { 0x82, MQTT_PACKET_TYPE_SUBSCRIBE },   // 10000010
        { 0x90, MQTT_PACKET_TYPE_SUBACK },      // 10010000
        { 0xA2, MQTT_PACKET_TYPE_UNSUBSCRIBE }, // 10100010
        { 0xB0, MQTT_PACKET_TYPE_UNSUBACK },    // 10110000
        { 0xC0, MQTT_PACKET_TYPE_PINGREQ },     // 11000000
        { 0xD0, MQTT_PACKET_TYPE_PINGRESP },    // 11010000
        { 0xE0, MQTT_PACKET_TYPE_DISCONNECT },  // 11100000
        { 0xF0, MQTT_PACKET_TYPE_AUTH }         // 11110000
    }));

    switch (packet_type) {
      case MQTT_PACKET_TYPE_CONNECT:
        break;
      case MQTT_PACKET_TYPE_CONNACK:
        codec.state = MQTT_CODEC_STATE_CLIENT_SENT_BASIC_CONNECT;
        break;
      default:
        codec.state = MQTT_CODEC_STATE_SERVER_RECEIVED_BASIC_CONNECT;
        break;
    }

    REQUIRE(mqtt_header_decode_first_byte(&codec, byte) == MQTT_RESULT_DONE);
    REQUIRE(codec.decoder.packet.header.type == packet_type);
    REQUIRE(codec.decoder.state == mqtt_header_decode_remaining_length);
  }

  SECTION("aborts with an error if the packet type is reserved") {
    codec.protocol_version = (uint8_t)GENERATE(5, 4);
    codec.state = MQTT_CODEC_STATE_SERVER_SENT_CONNACK;
    REQUIRE(mqtt_header_decode_first_byte(&codec, 0x00) == MQTT_RESULT_ERROR);
    fails_with(&codec, MQTT_REASON_CODE_MALFORMED_PACKET, MQTT_REASON_BAD_PACKET_TYPE);
  }

  SECTION("aborts with an error if the packet type is forbidden") {
    codec.protocol_version = 4;
    codec.state = MQTT_CODEC_STATE_SERVER_SENT_CONNACK;
    REQUIRE(mqtt_header_decode_first_byte(&codec, 0xF0) == MQTT_RESULT_ERROR); // Auth packet
    fails_with(&codec, MQTT_REASON_CODE_MALFORMED_PACKET, MQTT_REASON_BAD_PACKET_TYPE);
  }

  SECTION("recognizes publish flags correctly") {
    codec.state = MQTT_CODEC_STATE_SERVER_RECEIVED_BASIC_CONNECT;
    auto [byte, dup, qos, retain] = GENERATE(table<mqtt_byte, int, int, int>({
                                                                                 { 0x30, 0, 0, 0 }, // 00110000
                                                                                 { 0x31, 0, 0, 1 }, // 00110001
                                                                                 { 0x32, 0, 1, 0 }, // 00110010
                                                                                 { 0x33, 0, 1, 1 }, // 00110011
                                                                                 { 0x34, 0, 2, 0 }, // 00110100
                                                                                 { 0x35, 0, 2, 1 }, // 00110101
                                                                                 { 0x38, 1, 0, 0 }, // 00111000
                                                                                 { 0x39, 1, 0, 1 }, // 00111001
                                                                                 { 0x3A, 1, 1, 0 }, // 00111010
                                                                                 { 0x3B, 1, 1, 1 }, // 00111011
                                                                                 { 0x3C, 1, 2, 0 }, // 00111100
                                                                                 { 0x3D, 1, 2, 1 }  // 00111101
                                                                             }));

    REQUIRE(mqtt_header_decode_first_byte(&codec, byte) == MQTT_RESULT_DONE);
    REQUIRE(codec.decoder.packet.header.type == MQTT_PACKET_TYPE_PUBLISH);
    REQUIRE(codec.decoder.packet.body.publish.flags.dup == dup);
    REQUIRE(codec.decoder.packet.body.publish.flags.qos == qos);
    REQUIRE(codec.decoder.packet.body.publish.flags.retain == retain);
  }

  SECTION("Spec: Where a flag bit is marked as \"Reserved\", it MUST be set to the value listed [MQTT-2.1.3-1]") {
    mqtt_byte flags = (mqtt_byte)GENERATE(range(0u, 0xFu));
    mqtt_packet_type packet_type;
    mqtt_byte byte;
    mqtt_result result;

    SECTION("packets with reserved flags 0000") {
      packet_type = GENERATE(MQTT_PACKET_TYPE_CONNECT,
          MQTT_PACKET_TYPE_CONNACK,
          MQTT_PACKET_TYPE_PUBACK,
          MQTT_PACKET_TYPE_PUBREC,
          MQTT_PACKET_TYPE_PUBCOMP,
          MQTT_PACKET_TYPE_SUBACK,
          MQTT_PACKET_TYPE_UNSUBACK,
          MQTT_PACKET_TYPE_PINGREQ,
          MQTT_PACKET_TYPE_PINGRESP,
          MQTT_PACKET_TYPE_DISCONNECT,
          MQTT_PACKET_TYPE_AUTH);

      switch (packet_type) {
        case MQTT_PACKET_TYPE_CONNECT:
          break;
        case MQTT_PACKET_TYPE_CONNACK:
          codec.state = MQTT_CODEC_STATE_CLIENT_SENT_BASIC_CONNECT;
          break;
        default:
          codec.state = MQTT_CODEC_STATE_SERVER_RECEIVED_BASIC_CONNECT;
          break;
      }

      byte = ((mqtt_byte)(packet_type << 4u)) | flags;
      result = mqtt_header_decode_first_byte(&codec, byte);
      if (flags != 0) {
        REQUIRE(result == MQTT_RESULT_ERROR);
        fails_with(&codec, MQTT_REASON_CODE_MALFORMED_PACKET, MQTT_REASON_BAD_HEADER_FLAGS);
      } else {
        REQUIRE(result == MQTT_RESULT_DONE);
      }
    }

    SECTION("packets with reserved flags 0010") {
      packet_type = GENERATE(MQTT_PACKET_TYPE_PUBREL, MQTT_PACKET_TYPE_SUBSCRIBE, MQTT_PACKET_TYPE_UNSUBSCRIBE);
      if (packet_type != MQTT_PACKET_TYPE_CONNECT) {
        codec.state = MQTT_CODEC_STATE_SERVER_RECEIVED_BASIC_CONNECT;
      }
      byte = ((mqtt_byte)(packet_type << 4u)) | flags;
      result = mqtt_header_decode_first_byte(&codec, byte);
      if (flags != 0x2u) {
        REQUIRE(result == MQTT_RESULT_ERROR);
        fails_with(&codec, MQTT_REASON_CODE_MALFORMED_PACKET, MQTT_REASON_BAD_HEADER_FLAGS);
      } else {
        REQUIRE(result == MQTT_RESULT_DONE);
      }
    }
  }

  SECTION("Spec: A PUBLISH Packet MUST NOT have both QoS bits set to 1 [MQTT-3.3.1-4]") {
    codec.state = MQTT_CODEC_STATE_SERVER_RECEIVED_BASIC_CONNECT;
    mqtt_byte byte = (mqtt_byte)GENERATE(0x36, 0x37, 0x3E, 0x3F); // 00110110, 00110111, 00111110, 00111111
    REQUIRE(mqtt_header_decode_first_byte(&codec, byte) == MQTT_RESULT_ERROR);
    fails_with(&codec, MQTT_REASON_CODE_MALFORMED_PACKET, MQTT_REASON_BAD_HEADER_FLAGS);
  }

  SECTION("Spec: The first packet sent from the Client to the Server MUST be a CONNECT packet [MQTT-3.1.0-1]") {
    mqtt_packet_type packet_type;
    mqtt_byte byte;
    mqtt_result result;

    SECTION("packets with reserved flags 0000 or PUBLISH") {
      packet_type = GENERATE(MQTT_PACKET_TYPE_CONNECT,
          MQTT_PACKET_TYPE_CONNACK,
          MQTT_PACKET_TYPE_PUBLISH,
          MQTT_PACKET_TYPE_PUBACK,
          MQTT_PACKET_TYPE_PUBREC,
          MQTT_PACKET_TYPE_PUBCOMP,
          MQTT_PACKET_TYPE_SUBACK,
          MQTT_PACKET_TYPE_UNSUBACK,
          MQTT_PACKET_TYPE_PINGREQ,
          MQTT_PACKET_TYPE_PINGRESP,
          MQTT_PACKET_TYPE_DISCONNECT,
          MQTT_PACKET_TYPE_AUTH);
      byte = (mqtt_byte)(packet_type << 4u);
      result = mqtt_header_decode_first_byte(&codec, byte);
      if (packet_type == MQTT_PACKET_TYPE_CONNECT) {
        REQUIRE(result == MQTT_RESULT_DONE);
      } else {
        REQUIRE(result == MQTT_RESULT_ERROR);
        fails_with(&codec, MQTT_REASON_CODE_PROTOCOL_ERROR, MQTT_REASON_CONNECT_NOT_SENT);
      }
    }

    SECTION("packets with reserved flags 0010") {
      packet_type = GENERATE(MQTT_PACKET_TYPE_PUBREL, MQTT_PACKET_TYPE_SUBSCRIBE, MQTT_PACKET_TYPE_UNSUBSCRIBE);
      byte = ((mqtt_byte)(packet_type << 4u)) | 0x2u;
      result = mqtt_header_decode_first_byte(&codec, byte);
      REQUIRE(result == MQTT_RESULT_ERROR);
      fails_with(&codec, MQTT_REASON_CODE_PROTOCOL_ERROR, MQTT_REASON_CONNECT_NOT_SENT);
    }
  }

  SECTION("Spec: The Server MUST process a second CONNECT packet sent from a Client as a Protocol Error [MQTT-3.1.0-2]") {
    REQUIRE(mqtt_header_decode_first_byte(&codec, 0x10) == MQTT_RESULT_DONE);
    REQUIRE(mqtt_header_decode_first_byte(&codec, 0x10) == MQTT_RESULT_ERROR);
    fails_with(&codec, MQTT_REASON_CODE_PROTOCOL_ERROR, MQTT_REASON_CONNECT_ALREADY_RECEIVED);
  }

  SECTION("both basic and enhanced auth") {
    SECTION("Spec: The Server MUST acknowledge the CONNECT packet with a CONNACK packet containing a 0x00 (Success) Reason Code [MQTT-3.1.4-5]") {

    }

    SECTION("Spec: The Server MUST NOT send more than one CONNACK in a Network Connection [MQTT-3.2.0-2]") {

    }
  }

  SECTION("enhanced auth only") {
    SECTION("Spec: If the Server does not support the Authentication Method supplied by the Client, it MAY send a CONNACK with a Reason Code of 0x8C (Bad authentication method) or 0x87 (Not Authorized) as described in section 4.13 and MUST close the Network Connection [MQTT-4.12.0-1]") {

    }

    SECTION("Spec: If the Server requires additional information to complete the authentication, it can send an AUTH packet to the Client. This packet MUST contain a Reason Code of 0x18 (Continue authentication) [MQTT-4.12.0-2]") {

    }

    SECTION("Spec: The Client responds to an AUTH packet from the Server by sending a further AUTH packet. This packet MUST contain a Reason Code of 0x18 (Continue authentication) [MQTT-4.12.0-3]") {

    }

    SECTION("Spec: If the Client does not include an Authentication Method in the CONNECT, the Server MUST NOT send an AUTH packet, and it MUST NOT send an Authentication Method in the CONNACK packet [MQTT-4.12.0-6]") {

    }

    SECTION("Spec: If the Client does not include an Authentication Method in the CONNECT, the Client MUST NOT send an AUTH packet to the Server [MQTT-4.12.0-7]") {

    }

    SECTION("Spec: If the Client supplied an Authentication Method in the CONNECT packet it can initiate a re-authentication at any time after receiving a CONNACK. It does this by sending an AUTH packet with a Reason Code of 0x19 (Re-authentication). The Client MUST set the Authentication Method to the same value as the Authentication Method originally used to authenticate the Network Connection [MQTT-4.12.1-1]") {

    }

    SECTION("Spec: If the re-authentication fails, the Client or Server SHOULD send DISCONNECT with an appropriate Reason Code as described in section 4.13, and MUST close the Network Connection [MQTT-4.12.1-2]") {

    }
  }
}

TEST_CASE("mqtt_header_decode_remaining_length", "[unit][shared][header][decode]") {
  mqtt_codec_settings settings;
  mqtt_codec_settings_init(&settings);
  mqtt_codec codec;
  mqtt_codec_init(&codec, &settings, nullptr);
  codec.protocol_version = 5;

  SECTION("parses the remaining length correctly and moves on to the proper state") {
    codec.decoder.packet.header.type = MQTT_PACKET_TYPE_CONNECT;
    mqtt_decoder_state decoder_state = mqtt_connect_decode_protocol_name;

    SECTION("with values up to 127") {
      auto [byte1, remaining_length] = GENERATE(table<mqtt_byte, mqtt_intv>({
          { 0x0, 0 },   // min
          { 0x7F, 127 } // max
      }));
      REQUIRE(mqtt_header_decode_remaining_length(&codec, byte1) == MQTT_RESULT_DONE);
      REQUIRE(codec.decoder.packet.remaining_length == remaining_length + 1);
      REQUIRE(codec.decoder.state == decoder_state);
    }

    SECTION("with values up to 16,383") {
      auto [byte1, byte2, remaining_length] = GENERATE(table<mqtt_byte, mqtt_byte, mqtt_intv>({
          { 0x80, 0x01, 128 },  // min
          { 0xFF, 0x7F, 16383 } // max
      }));
      REQUIRE(mqtt_header_decode_remaining_length(&codec, byte1) == MQTT_RESULT_IGNORE);
      REQUIRE(mqtt_header_decode_remaining_length(&codec, byte2) == MQTT_RESULT_DONE);
      REQUIRE(codec.decoder.packet.remaining_length == remaining_length + 1);
      REQUIRE(codec.decoder.state == decoder_state);
    }

    SECTION("with values up to 2,097,151") {
      auto [byte1, byte2, byte3, remaining_length] = GENERATE(table<mqtt_byte, mqtt_byte, mqtt_byte, mqtt_intv>({
          { 0x80, 0x80, 0x01, 16384 },  // min
          { 0xFF, 0xFF, 0x7F, 2097151 } // max
      }));
      REQUIRE(mqtt_header_decode_remaining_length(&codec, byte1) == MQTT_RESULT_IGNORE);
      REQUIRE(mqtt_header_decode_remaining_length(&codec, byte2) == MQTT_RESULT_IGNORE);
      REQUIRE(mqtt_header_decode_remaining_length(&codec, byte3) == MQTT_RESULT_DONE);
      REQUIRE(codec.decoder.packet.remaining_length == remaining_length + 1);
      REQUIRE(codec.decoder.state == decoder_state);
    }

    SECTION("with values up to 268,435,455") {
      auto [byte1, byte2, byte3, byte4, remaining_length] =
          GENERATE(table<mqtt_byte, mqtt_byte, mqtt_byte, mqtt_byte, mqtt_intv>({
              { 0x80, 0x80, 0x80, 0x01, 2097152 },  // min
              { 0xFF, 0xFF, 0xFF, 0x7F, 268435455 } // max
          }));
      REQUIRE(mqtt_header_decode_remaining_length(&codec, byte1) == MQTT_RESULT_IGNORE);
      REQUIRE(mqtt_header_decode_remaining_length(&codec, byte2) == MQTT_RESULT_IGNORE);
      REQUIRE(mqtt_header_decode_remaining_length(&codec, byte3) == MQTT_RESULT_IGNORE);
      REQUIRE(mqtt_header_decode_remaining_length(&codec, byte4) == MQTT_RESULT_DONE);
      REQUIRE(codec.decoder.packet.remaining_length == remaining_length + 1);
      REQUIRE(codec.decoder.state == decoder_state);
    }
  }

  SECTION("aborts with an error if there was an error parsing the number") {

    SECTION("Spec: The maximum number of bytes in the Variable Byte Integer field is four") {
      mqtt_byte byte = 0xFF;
      REQUIRE(mqtt_header_decode_remaining_length(&codec, byte) == MQTT_RESULT_IGNORE);
      REQUIRE(mqtt_header_decode_remaining_length(&codec, byte) == MQTT_RESULT_IGNORE);
      REQUIRE(mqtt_header_decode_remaining_length(&codec, byte) == MQTT_RESULT_IGNORE);
      REQUIRE(mqtt_header_decode_remaining_length(&codec, byte) == MQTT_RESULT_ERROR);
      REQUIRE(codec.decoder.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
    }

    SECTION("Spec: The encoded value MUST use the minimum number of bytes necessary to represent the value [MQTT-1.5.5-1]") {
      mqtt_byte byte = 0x81;
      REQUIRE(mqtt_header_decode_remaining_length(&codec, byte) == MQTT_RESULT_IGNORE);
      byte = 0;
      REQUIRE(mqtt_header_decode_remaining_length(&codec, byte) == MQTT_RESULT_ERROR);
      REQUIRE(codec.decoder.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
    }
  }
}