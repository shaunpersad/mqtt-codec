/*
 * A C program that uses the codec through its public headers only. A server decodes an MQTT 3.1.1 CONNECT, then
 * encodes the CONNACK that accepts it.
 *
 * It also checks mqtt_codec_fail with a code above 0xFF. C lets a program pass any int as an enum, so the codec must
 * handle it. C++ cannot make that value without undefined behavior, so the Catch2 tests cannot check it.
 */

#include <mqtt_codec/mqtt_codec.h>
#include <stdio.h>
#include <string.h>

static int connects;

static mqtt_result on_connect_end(mqtt_codec *codec) {
  (void)codec;
  connects++;
  return MQTT_RESULT_DONE;
}

static int fail(const char *what) {
  fprintf(stderr, "smoke test failed: %s\n", what);
  return 1;
}

int main(void) {
  static const mqtt_byte connect[] = { 0x10, 0x0d, 0x00, 0x04, 'M', 'Q', 'T', 'T', 0x04, 0x02, 0x00, 0x3c, 0x00, 0x01, 'c' };
  static const mqtt_byte expected_connack[] = { 0x20, 0x02, 0x00, 0x00 };
  mqtt_codec_settings settings;
  mqtt_codec codec;
  mqtt_message connack;
  mqtt_byte out[16];
  size_t length = 0;

  mqtt_codec_settings_init(&settings);
  settings.on_connect_end = on_connect_end;
  mqtt_codec_init(&codec, MQTT_CODEC_MODE_SERVER, &settings, NULL);

  if (mqtt_codec_decode(&codec, connect, sizeof(connect)) != MQTT_RESULT_DONE || connects != 1) {
    return fail("decode the CONNECT");
  }
  memset(&connack, 0, sizeof(connack));
  connack.type = MQTT_PACKET_TYPE_CONNACK;
  if (mqtt_codec_encode(&codec, &connack, out, sizeof(out), &length) != MQTT_RESULT_DONE) {
    return fail("encode the CONNACK");
  }
  if (length != sizeof(expected_connack) || memcmp(out, expected_connack, length) != 0) {
    return fail("the CONNACK bytes");
  }
  if (codec.connection_state != MQTT_CODEC_CONNECTION_STATE_CONNECTED) {
    return fail("the connection state");
  }
  mqtt_codec_init(&codec, MQTT_CODEC_MODE_SERVER, &settings, NULL);
  if (mqtt_codec_fail(&codec, (mqtt_reason_code)0x181, "test") != MQTT_RESULT_ERROR ||
      codec.decoder.reason_code != MQTT_REASON_CODE_UNSPECIFIED_ERROR) {
    return fail("mqtt_codec_fail with a code above 0xFF");
  }
  puts("ok");
  return 0;
}
