#include "../../_support/harness.h"

#include <catch_amalgamated.hpp>

using Events = std::vector<std::string>;

namespace {

const Factory a_new_server = [] {
  return new_server();
};
const Factory a_connecting_client = [] {
  return client_after(connect_message(4));
};
const Factory a_connected_server = [] {
  return connected_server(4);
};
const Factory a_connected_client = [] {
  return connected_client(4);
};
const Factory a_connecting_server = [] {
  return server_after(connect_v311());
};

enum Receiver { NEW_SERVER, CONNECTING_CLIENT, CONNECTED_SERVER, CONNECTED_CLIENT, CONNECTING_SERVER };

const Factory &receiver(int which) {
  switch (which) {
    case NEW_SERVER:
      return a_new_server;
    case CONNECTING_CLIENT:
      return a_connecting_client;
    case CONNECTED_SERVER:
      return a_connected_server;
    case CONNECTED_CLIENT:
      return a_connected_client;
    default:
      return a_connecting_server;
  }
}

/* One valid packet of each type other than PUBLISH, the endpoint that can receive it, and its result. */
auto valid_packets() {
  return Catch::Generators::table<std::string, int, mqtt_result>({
      { "10 12 00 04 4d 51 54 54 04 02 00 3c 00 06 63 6c 69 65 6e 74", NEW_SERVER, MQTT_RESULT_DONE },
      { "20 02 00 00", CONNECTING_CLIENT, MQTT_RESULT_DONE },
      { "40 02 00 01", CONNECTED_SERVER, MQTT_RESULT_DONE },
      { "50 02 00 01", CONNECTED_CLIENT, MQTT_RESULT_DONE },
      { "62 02 00 01", CONNECTED_SERVER, MQTT_RESULT_DONE },
      { "70 02 00 01", CONNECTED_CLIENT, MQTT_RESULT_DONE },
      { "82 06 00 01 00 01 61 00", CONNECTED_SERVER, MQTT_RESULT_DONE },
      { "90 03 00 01 00", CONNECTED_CLIENT, MQTT_RESULT_DONE },
      { "a2 05 00 01 00 01 61", CONNECTED_SERVER, MQTT_RESULT_DONE },
      { "b0 02 00 01", CONNECTED_CLIENT, MQTT_RESULT_DONE },
      { "c0 00", CONNECTED_SERVER, MQTT_RESULT_DONE },
      { "d0 00", CONNECTED_CLIENT, MQTT_RESULT_DONE },
      { "e0 00", CONNECTED_SERVER, MQTT_RESULT_CLOSE_CONNECTION },
  });
}

} // namespace

TEST_CASE(
    "v3.1.1 fixed header: the decoder accepts the flags that Table 2.2 lists [MQTT-2.2.2-1]", "[v311][fixed_header][decoder]") {
  auto row = GENERATE(valid_packets());
  Bytes bytes = hex(std::get<0>(row));

  Decoded result = decode_checked(receiver(std::get<1>(row)), bytes);

  INFO("bytes " << std::get<0>(row));
  REQUIRE(result.result == std::get<2>(row));
  REQUIRE(result.consumed == bytes.size());
}

TEST_CASE("v3.1.1 fixed header: the decoder rejects each flag that differs from Table 2.2 [MQTT-2.2.2-1] "
          "[MQTT-2.2.2-2]",
    "[v311][fixed_header][decoder]") {
  auto row = GENERATE(valid_packets());
  uint8_t flip = GENERATE(0x01, 0x02, 0x04, 0x08, 0x0F);
  Bytes bytes = hex(std::get<0>(row));
  bytes[0] = static_cast<uint8_t>(bytes[0] ^ flip);

  Decoded result = decode_checked(receiver(std::get<1>(row)), bytes);

  INFO("bytes " << to_hex(bytes));
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.consumed == 0);
  REQUIRE(result.events.empty());
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v3.1.1 fixed header: the decoder rejects packet type 0", "[v311][fixed_header][decoder]") {
  int which = GENERATE(CONNECTED_SERVER, CONNECTED_CLIENT);
  std::string bytes = GENERATE("00 00", "0f 00", "00 02 00 01");

  Decoded result = decode_checked(receiver(which), hex(bytes));

  INFO("receiver " << which << " bytes " << bytes);
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(result.consumed == 0);
  REQUIRE(result.events.empty());
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v3.1.1 fixed header: the decoder rejects packet type 15, which MQTT 3.1.1 reserves", "[v311][fixed_header][decoder]") {
  int which = GENERATE(CONNECTING_SERVER, CONNECTING_CLIENT, CONNECTED_SERVER, CONNECTED_CLIENT);
  std::string bytes = GENERATE("f0 00", "f0 02 18 00");

  Decoded result = decode_checked(receiver(which), hex(bytes));

  INFO("receiver " << which << " bytes " << bytes);
  REQUIRE(result.result == MQTT_RESULT_ERROR);
  REQUIRE(result.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(result.consumed == 0);
  REQUIRE(result.events.empty());
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE("v3.1.1 fixed header: the encoder refuses an AUTH packet", "[v311][fixed_header][encoder]") {
  int side = GENERATE(0, 1);
  EndpointPtr endpoint = side == 0 ? connected_server(4) : connected_client(4);

  Encoded encoded = encode(*endpoint, message_of(MQTT_PACKET_TYPE_AUTH, mqtt_reason_message{}));

  INFO((side == 0 ? "server" : "client"));
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
  REQUIRE(endpoint->codec.connection_state == MQTT_CODEC_CONNECTION_STATE_CONNECTED);
}

TEST_CASE("v3.1.1 fixed header: after an error the codec processes nothing more on the connection [MQTT-4.8.0-1]",
    "[v311][fixed_header][decoder]") {
  EndpointPtr server = connected_server(4);
  Decoded failed = decode(*server, hex("00 00"));

  Decoded after = decode(*server, hex("c0 00"));
  Encoded encoded = encode(*server, message_of(MQTT_PACKET_TYPE_PINGRESP));

  REQUIRE(failed.result == MQTT_RESULT_ERROR);
  REQUIRE(failed.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
  REQUIRE(after.result == MQTT_RESULT_ERROR);
  REQUIRE(after.reason_code == MQTT_REASON_CODE_MALFORMED_PACKET);
  REQUIRE(after.consumed == 0);
  REQUIRE(after.events.empty());
  REQUIRE(encoded.result == MQTT_RESULT_ERROR);
  REQUIRE(encoded.reason_code == MQTT_REASON_CODE_PROTOCOL_ERROR);
}

TEST_CASE("v3.1.1 fixed header: the decoder gives the same events for every split of a stream of packets "
          "[MQTT-6.0.0-2]",
    "[v311][fixed_header][decoder]") {
  Bytes bytes = connect_v311() + hex("82 06 00 01 00 01 61 01") + hex("32 06 00 01 61 00 02 7a") + hex("c0 00") + hex("e0 00");

  Decoded result = decode_checked(a_new_server, bytes);

  REQUIRE(result.result == MQTT_RESULT_CLOSE_CONNECTION);
  REQUIRE(result.consumed == bytes.size());
  REQUIRE(result.events == Events{ "connect_begin",
                               "client_identifier=\"client\"",
                               "connect_end protocol_version=4 clean_start=1 will=0 will_qos=0 will_retain=0 "
                               "username=0 password=0 keep_alive=60",
                               "subscribe_begin",
                               "topic_filter=\"a\"",
                               "subscription_options qos=1 no_local=0 retain_as_published=0 retain_handling=0",
                               "subscribe_end packet_identifier=1",
                               "publish_begin",
                               "topic_name=\"a\"",
                               "payload=\"z\"",
                               "publish_end dup=0 qos=1 retain=0 packet_identifier=2",
                               "pingreq",
                               "disconnect_begin",
                               "disconnect_end reason_code=0x00" });
  REQUIRE(result.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}

TEST_CASE(
    "v3.1.1 fixed header: the decoder rejects a packet larger than its maximum packet size", "[v311][fixed_header][decoder]") {
  Factory small_server = [] {
    return connected_server(4, [](mqtt_codec_settings &s) {
      s.maximum_packet_size = 20;
    });
  };
  Bytes fits = packet(0x30, str("a") + repeat('x', 15));
  Bytes too_large = packet(0x30, str("a") + repeat('x', 16));

  Decoded accepted = decode_checked(small_server, fits);
  Decoded rejected = decode_checked(small_server, too_large);

  REQUIRE(fits.size() == 20);
  REQUIRE(accepted.result == MQTT_RESULT_DONE);
  REQUIRE(accepted.events.back() == "publish_end dup=0 qos=0 retain=0 packet_identifier=0");
  REQUIRE(rejected.result == MQTT_RESULT_ERROR);
  REQUIRE(rejected.reason_code == MQTT_REASON_CODE_PACKET_TOO_LARGE);
  REQUIRE(rejected.consumed == 1);
  REQUIRE(rejected.events.empty());
  REQUIRE(rejected.state == MQTT_CODEC_CONNECTION_STATE_CLOSED);
}
