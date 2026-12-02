/*
 * A C program that uses the codec through its public headers only. A server decodes an MQTT 3.1.1 CONNECT, then
 * encodes the CONNACK that accepts it.
 *
 * It also checks that mqtt_codec_fail stores 0x80 for a code that is not an error. The code is 0x10 because a
 * compiler can make the enum as small as a char, so a value above 0xFF would not reach the codec intact.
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
  if (mqtt_codec_fail(&codec, MQTT_REASON_CODE_NO_MATCHING_SUBSCRIBERS, "test") != MQTT_RESULT_ERROR ||
      codec.decoder.reason_code != MQTT_REASON_CODE_UNSPECIFIED_ERROR) {
    return fail("mqtt_codec_fail with a code below 0x80");
  }
  puts("ok");
  return 0;
}
