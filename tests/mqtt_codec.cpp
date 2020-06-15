#define CATCH_CONFIG_MAIN
#include "../src/mqtt_codec.h"

#include "../src/_shared/mqtt_header_decode.h"
#include "_catch/catch.hpp"

TEST_CASE("mqtt_codec_settings_init", "[unit][api][settings][init]") {
  mqtt_codec_settings settings;
  SECTION("sets the settings to 0") {
    settings.max_packet_size = 10;
    mqtt_codec_settings_init(&settings);
    REQUIRE(settings.max_packet_size == 0);
  }
}

TEST_CASE("mqtt_codec_init", "[unit][api][codec][init]") {
  mqtt_codec_settings settings;
  mqtt_codec_settings_init(&settings);
  mqtt_codec codec;

  SECTION("sets settings max packet size to its default if not supplied") {
    mqtt_codec_init(&codec, &settings, nullptr);
    REQUIRE(codec.settings->max_packet_size == MQTT_MAX_PACKET_SIZE);
  }

  SECTION("sets settings max packet size to its default if the value is greater than the allowed packet size") {
    settings.max_packet_size = MQTT_MAX_PACKET_SIZE + 1;
    mqtt_codec_init(&codec, &settings, nullptr);
    REQUIRE(codec.settings->max_packet_size == MQTT_MAX_PACKET_SIZE);
  }

  SECTION("sets settings receive maximum to its default if not supplied") {
    mqtt_codec_init(&codec, &settings, nullptr);
    REQUIRE(codec.settings->receive_maximum == MQTT_MAX_RECEIVE_MAXIMUM);
  }

  SECTION("sets the codec to 0, with the settings and context applied, and with the proper states") {
    settings.max_packet_size = 10;
    settings.receive_maximum = 15;
    int context = 20;
    codec.state = MQTT_CODEC_STATE_SERVER_RECEIVED_CONNECT;
    mqtt_codec_init(&codec, &settings, &context);
    REQUIRE(codec.settings == &settings);
    REQUIRE(codec.settings->max_packet_size == 10);
    REQUIRE(codec.settings->receive_maximum == 15);
    REQUIRE((*(int *)codec.context) == 20);
    REQUIRE(codec.state == MQTT_CODEC_STATE_NONE);
    REQUIRE(codec.decoder.state == mqtt_header_decode_first_byte);
  }
}

mqtt_result second_state(mqtt_codec *codec, const mqtt_byte byte) {
  *(mqtt_byte *)codec->context = byte;
  codec->decoder.state = mqtt_header_decode_first_byte;
  return MQTT_RESULT_DONE;
}

mqtt_result first_state(mqtt_codec *codec, const mqtt_byte byte) {
  *(mqtt_byte *)codec->context = byte;
  codec->decoder.state = second_state;
  return MQTT_RESULT_DONE;
}

mqtt_result skip_3(mqtt_codec *codec, const mqtt_byte byte) {
  *(mqtt_byte *)codec->context = byte;
  codec->decoder.data_parsed += 2;
  codec->decoder.state = second_state;
  return MQTT_RESULT_DONE;
}

mqtt_result error_third_state(mqtt_codec *codec, const mqtt_byte byte) {
  *(mqtt_byte *)codec->context = byte;
  codec->decoder.state = mqtt_header_decode_first_byte;
  return MQTT_RESULT_DONE;
}

mqtt_result error_second_state(mqtt_codec *codec, const mqtt_byte byte) {
  *(mqtt_byte *)codec->context = byte;
  codec->decoder.state = error_third_state;
  return MQTT_RESULT_ERROR;
}

mqtt_result error_first_state(mqtt_codec *codec, const mqtt_byte byte) {
  *(mqtt_byte *)codec->context = byte;
  codec->decoder.state = error_second_state;
  return MQTT_RESULT_DONE;
}

TEST_CASE("mqtt_codec_decode", "[unit][api][codec][decode]") {
  mqtt_codec_settings settings;
  mqtt_codec_settings_init(&settings);
  mqtt_codec codec;
  mqtt_byte context;
  mqtt_codec_init(&codec, &settings, &context);

  SECTION("decodes each byte in the data") {
    mqtt_byte data[2] = { 'a', 'b' };
    codec.decoder.state = first_state;
    codec.decoder.packet.remaining_length = 2;
    mqtt_codec_decode(&codec, data, 2);
    REQUIRE(context == 'b');
    REQUIRE(codec.decoder.packet.remaining_length == 0);
  }

  SECTION("can be interrupted/resumed") {
    mqtt_byte data[2] = { 'a', 'b' };
    codec.decoder.state = first_state;
    codec.decoder.packet.remaining_length = 2;
    mqtt_codec_decode(&codec, data, 1);
    REQUIRE(context == 'a');
    REQUIRE(codec.decoder.packet.remaining_length == 1);
    mqtt_codec_decode(&codec, &data[1], 1);
    REQUIRE(context == 'b');
    REQUIRE(codec.decoder.packet.remaining_length == 0);
  }

  SECTION("aborts decoding if an error is encountered") {
    mqtt_byte data[3] = { 'c', 'd', 'e' };
    codec.decoder.state = error_first_state;
    codec.decoder.packet.remaining_length = 3;
    REQUIRE(mqtt_codec_decode(&codec, data, 3) == MQTT_RESULT_ERROR);
    REQUIRE(context == 'd');
    REQUIRE(codec.decoder.packet.remaining_length == 2);
  }

  SECTION("aborts decoding as a malformed packet if the reported length is shorter than the packet") {
    mqtt_byte data[2] = { 'a', 'b' };
    codec.decoder.state = first_state;
    codec.decoder.packet.remaining_length = 1;
    REQUIRE(mqtt_codec_decode(&codec, data, 2) == MQTT_RESULT_ERROR);
    REQUIRE(context == 'a');
    REQUIRE(codec.decoder.packet.remaining_length == 0);
    REQUIRE(codec.decoder.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  }

  SECTION("aborts decoding as a malformed packet if the packet ends before the reported length") {
    mqtt_byte data[2] = { 'a', 'b' };
    codec.decoder.state = second_state;
    codec.decoder.packet.remaining_length = 2;
    REQUIRE(mqtt_codec_decode(&codec, data, 2) == MQTT_RESULT_ERROR);
    REQUIRE(context == 'a');
    REQUIRE(codec.decoder.packet.remaining_length == 1);
    REQUIRE(codec.decoder.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  }

  //  SECTION("correctly handles cases where the state skips to the end") {
  //    mqtt_byte data[4] = { 'a', 'b', 'c', 'd' };
  //    codec.decoder.state = skip_3;
  //    codec.decoder.packet.remaining_length = 3;
  //    mqtt_codec_decode(&codec, data, 3);
  //    REQUIRE(context == 'a');
  //    REQUIRE(codec.decoder.packet.remaining_length == 0);
  //  }
  //
  //  SECTION("correctly handles cases where the state skips some bytes") {
  //    mqtt_byte data[4] = { 'a', 'b', 'c', 'd' };
  //    codec.decoder.state = skip_3;
  //    codec.decoder.packet.remaining_length = 4;
  //    mqtt_codec_decode(&codec, data, 4);
  //    REQUIRE(context == 'd');
  //    REQUIRE(codec.decoder.packet.remaining_length == 0);
  //  }
  //
  //  SECTION("aborts if the state skips more bytes than are in the packet") {
  //    mqtt_byte data[4] = { 'a', 'b', 'c', 'd' };
  //    codec.decoder.state = skip_3;
  //    codec.decoder.packet.remaining_length = 2;
  //    REQUIRE(mqtt_codec_decode(&codec, data, 2) == MQTT_RESULT_ERROR);
  //    REQUIRE(context == 'a');
  //    REQUIRE(codec.decoder.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  //  }
}