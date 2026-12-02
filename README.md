# mqtt-codec

A streaming MQTT 3.1.1 and MQTT 5.0 encoder and decoder in C99. You give it bytes from the network, and it calls your callbacks with what it finds. You describe a packet, and it writes the bytes. It checks every protocol rule that a codec can check. It has no dependencies and allocates no memory.

The codec covers every packet and property in both versions. Releases follow [Semantic Versioning](https://semver.org). The public API is the two headers in `include/mqtt_codec`.

## Core tenets

The codec keeps these promises, so you can rely on them:

- **Streaming.** The decoder reads one byte at a time and keeps its place between calls. Bytes can arrive in chunks of any size.
- **No allocation.** The codec never allocates or copies. Callbacks get pointers into your input buffer. The encoder writes into a buffer that you supply.
- **Callbacks in wire order.** The decoder calls a callback for each string, binary field, payload, and property. Fixed-size fields, such as flags and Packet Identifiers, are in `codec->decoder.packet` when the packet's end callback runs.
- **Strict.** The codec rejects everything that the specification calls malformed or a protocol error, with the Reason Code that the specification names. The encoder checks outgoing packets the same way, so a strict peer accepts everything you send.
- **Both versions.** The CONNECT selects MQTT 3.1.1 or MQTT 5.0. MQTT 3.1 is out of scope.
- **Aware of the connection.** A codec is a client or a server. It tracks the connection state, and it enforces the limits that each side announces.
- **Portable.** The library is C99 and needs only the C standard library. The tests use C++, but a project that uses the codec never needs it.
- **Traced to the specification.** Each normative statement that a codec can check has a test with the statement ID in its name.

Your application owns everything else: sockets, TLS, keep alive timers, session storage, Packet Identifier allocation, the topic alias map, authentication methods, subscriptions, and the decision to accept a connection.

## Install

With CMake, fetch a release tag:

```cmake
include(FetchContent)
FetchContent_Declare(mqtt_codec
    GIT_REPOSITORY https://github.com/shaunpersad/mqtt-codec.git
    GIT_TAG v1.0.0)
FetchContent_MakeAvailable(mqtt_codec)
target_link_libraries(my_app PRIVATE mqtt_codec::mqtt_codec)
```

`add_subdirectory` works the same way with a copy of the repository. To install it system-wide instead:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DMQTT_CODEC_BUILD_TESTS=OFF
cmake --build build
cmake --install build
```

Then use `find_package(mqtt_codec 1.0 REQUIRED)` in CMake, or `pkg-config --cflags --libs mqtt_codec` with any other build system.

## Usage

Each connection gets its own codec. The settings hold your callbacks and must outlive the codec. `include/mqtt_codec/mqtt.h` documents every type, setting, and callback.

```c
#include <mqtt_codec/mqtt_codec.h>

static mqtt_result on_publish_end(mqtt_codec *codec) {
  const mqtt_publish_packet *publish = &codec->decoder.packet.body.publish;
  return deliver(codec->context, publish->flags.qos, publish->packet_identifier);
}

mqtt_codec_settings settings;
mqtt_codec_settings_init(&settings);
settings.on_publish_topic_name = on_topic_name;
settings.on_publish_payload = on_payload;
settings.on_publish_end = on_publish_end;

mqtt_codec codec;
mqtt_codec_init(&codec, MQTT_CODEC_MODE_SERVER, &settings, my_connection);
```

### Decode

Pass bytes as they arrive:

```c
mqtt_result result = mqtt_codec_decode(&codec, buffer, received);
if (result == MQTT_RESULT_ERROR) {
  mqtt_message reply;
  if (mqtt_codec_error_reply(&codec, &reply)) {
    send_message(&codec, &reply); /* A CONNACK or DISCONNECT that tells the peer why. */
  }
  close_connection();
} else if (result == MQTT_RESULT_CLOSE_CONNECTION) {
  close_connection(); /* A DISCONNECT, or a CONNACK that refused the connection. */
}
```

A few things to know:

- A string or payload can arrive in several chunks. Each call gets the chunk's `length` and the field's `total_length`. Act on a field only when you have all of it.
- On an error, `codec.decoder.reason_code` and `codec.decoder.reason_string` say what went wrong.
- The codec updates its state before each end callback. So `on_connect_end` can encode the CONNACK right away.
- To refuse a connection, encode the refusing CONNACK in `on_connect_end`. The decoder then stops before any packets that the client sent after its CONNECT. If you decide later, ignore those packets until you send the CONNACK.

### Encode

Describe the packet, ask for its size, then encode it into a buffer:

```c
mqtt_message message = {0};
message.type = MQTT_PACKET_TYPE_PUBLISH;
message.body.publish.qos = 1;
message.body.publish.packet_identifier = 7;
message.body.publish.topic_name.data = (const mqtt_byte *)"sensors/1";
message.body.publish.topic_name.length = 9;
message.body.publish.payload.data = payload;
message.body.publish.payload.length = payload_length;

size_t length = 0;
if (mqtt_codec_encode(&codec, &message, NULL, 0, &length) == MQTT_RESULT_ERROR) {
  /* codec.encoder.reason_code says which rule the message breaks. */
}
mqtt_codec_encode(&codec, &message, out, length, &length);
```

Encode each packet just before you send it, because the codec updates its state on each successful encode. To send a large payload without a copy, set `payload.data` to NULL. The encoder then writes everything except the payload, and you send the payload after it.

### Limits

`codec.local_limits` holds the limits this side announced, and the decoder enforces them. `codec.peer_limits` holds the limits the peer announced, and the encoder enforces them. To announce a limit, set it in the CONNECT or CONNACK you send. `settings.maximum_packet_size` caps the packet size that the decoder accepts.

## Development

The build needs CMake 3.21. The tests also need a C++17 compiler.

```bash
cmake --preset dev
cmake --build --preset dev
ctest --preset dev
```

The `dev` preset builds with sanitizers. `release` builds optimized code, `c-only` builds without a C++ compiler, and `libfuzzer` builds the coverage-guided fuzz targets. Each preset treats warnings as errors.

Before a change merges, CI checks these things:

- The tests pass with gcc and clang, on Linux and macOS.
- The code matches `.clang-format`. Run `tools/format.sh check`, or `tools/format.sh fix` to reformat.
- Every normative statement has a test or a reason it does not apply. Run `python3 tests/spec/coverage/check.py`.
- Both fuzz targets run clean under libFuzzer. The `dev` build also has a standalone fuzz driver: `./build/dev/mqtt_codec_fuzz --iterations 1000000`.

A change to a protocol rule needs a test with the statement ID in its name. A change that breaks the public API needs a new major version. `tests/spec/README.md` explains how the spec tests are organized, and the choices made where the specification leaves room.

## Specifications

- [MQTT Version 5.0](https://docs.oasis-open.org/mqtt/mqtt/v5.0/mqtt-v5.0.html)
- [MQTT Version 3.1.1](https://docs.oasis-open.org/mqtt/mqtt/v3.1.1/mqtt-v3.1.1.html)

## License

See [LICENSE](LICENSE).
