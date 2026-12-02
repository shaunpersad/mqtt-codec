# mqtt-codec

mqtt-codec is a streaming encoder and decoder for MQTT 3.1.1 and MQTT 5.0, written in C99. It turns bytes from a network connection into callbacks, and it turns packet descriptions into bytes. It enforces every rule of the MQTT wire protocol that a codec can check. It does not open sockets, run timers, or store sessions.

## Status

The codec supports every packet, property, and rule of MQTT 3.1.1 and MQTT 5.0 that a codec can check. The public API is the two headers in `include/mqtt_codec`. Releases follow [Semantic Versioning](https://semver.org), so only a new major version can break code that uses the public API.

## Core tenets

Every part of the codec follows these rules, so code that uses the codec can rely on them.

1. **Stream byte by byte.** The decoder is a state machine that consumes one byte at a time. Input can arrive in chunks of any size, split at any byte. The decoder never buffers a whole packet. For valid input, the decoder produces the same callbacks for every split of the same bytes. A field that breaks a rule can differ: a split can deliver the chunks before the bad byte, which one call would not deliver. So act on a field only after its chunks reach `total_length`.

2. **Allocate nothing, copy nothing.** The caller owns all memory. The codec struct holds all decoder and encoder state. The decoder gives each callback a pointer into the caller's own input buffer. The encoder writes into a buffer that the caller supplies. A PUBLISH payload can stay outside that buffer, so the caller can send a large payload without a copy.

3. **Report values through callbacks.** The decoder calls a callback for each variable-length field and each property, in wire order. Fixed-size fields, such as flags, Packet Identifiers, and Reason Codes, are in `decoder.packet` by the end callback. A string or binary field can arrive as more than one chunk, and each chunk carries the full length of the field. The caller sets only the callbacks it needs. A callback that returns anything other than `MQTT_RESULT_DONE` stops decoding with an error.

4. **Be strict and specific.** The codec rejects every input that the specification calls malformed or a protocol error. Each rejection sets the MQTT reason code that the specification names, and a short reason string. The encoder applies the same rules to outgoing packets, so the codec never sends a packet that a strict peer must reject.

5. **Support MQTT 3.1.1 and MQTT 5.0 in one codec.** The CONNECT packet selects the protocol version (4 for 3.1.1, 5 for 5.0). Every later packet follows the rules of that version. The codec does not support MQTT 3.1 (protocol name `MQIsdp`).

6. **Know the role and the connection state.** A codec runs as a client or as a server. It rejects packets that travel in the wrong direction, and packets that arrive in the wrong connection state. Examples are a second CONNECT, or a PUBLISH before the CONNACK.

7. **Enforce the limits that each side announces.** The codec records the limits that it sends to the peer: Receive Maximum, Maximum Packet Size, and Topic Alias Maximum. The decoder enforces them on incoming packets. The codec also records the limits and capabilities that the peer announces. The encoder enforces them on outgoing packets.

8. **Stay small and portable.** The code is C99 with no dependencies outside the C standard library. A C project builds and links the codec with only a C compiler. The test suite uses C++, and C++ is never a requirement for using the codec. Small layers build on each other. Data type codecs (integers, variable byte integers, binary data, UTF-8 strings, string pairs) make up the property codec. The data type codecs and the property codec make up the packet codecs.

9. **Trace every rule to the specification.** Each normative statement in the specification (for example `[MQTT-3.1.2-3]`) that applies to a codec has at least one test. The test name includes the statement ID. A coverage file lists the statements that do not apply to a codec, with the reason for each.

## Scope

The codec does these things:

- Decodes and encodes all 15 MQTT control packets, with all properties.
- Validates fixed header flags, lengths, data types, UTF-8 strings, topic names, topic filters, shared subscriptions, reason codes, and property rules.
- Tracks the connection state, including MQTT 5.0 enhanced authentication.
- Applies flow control: Receive Maximum in both directions.
- Validates topic aliases against the announced Topic Alias Maximum.

The application does these things:

- Network I/O, TLS, and WebSocket framing.
- Keep alive timers.
- Session state: stored messages, in-flight retries, and packet identifier allocation.
- The map from topic alias to topic name. The codec validates each alias, and the application stores the map, because a full map needs memory that the codec does not allocate.
- The decision to accept or refuse a CONNECT, and the CONNACK that reports it.
- The authentication method. The codec checks the order of the AUTH packets, and the application checks their content.
- Subscription matching and message routing.

## Add the codec to a C project

The codec needs a C99 compiler and nothing else. Use one of these:

- **CMake, fetched.** Fetch a release tag at configure time:

  ```cmake
  include(FetchContent)
  FetchContent_Declare(mqtt_codec
      GIT_REPOSITORY https://github.com/shaunpersad/mqtt-codec.git
      GIT_TAG v1.0.0)
  FetchContent_MakeAvailable(mqtt_codec)
  target_link_libraries(my_app PRIVATE mqtt_codec::mqtt_codec)
  ```

- **CMake, from source.** Add the repository to your project, for example as a Git submodule, then link the target:

  ```cmake
  add_subdirectory(third_party/mqtt-codec)
  target_link_libraries(my_app PRIVATE mqtt_codec::mqtt_codec)
  ```

  When another project fetches or adds the codec, the codec's tests and install rules are off.

- **CMake, installed.** Install the codec, then find it:

  ```cmake
  find_package(mqtt_codec 1.0 REQUIRED)
  target_link_libraries(my_app PRIVATE mqtt_codec::mqtt_codec)
  ```

- **Any other build system.** The install includes a pkg-config file:

  ```bash
  cc -std=c99 $(pkg-config --cflags mqtt_codec) my_app.c $(pkg-config --libs mqtt_codec) -o my_app
  ```

To install the codec without building the tests, which need C++:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DMQTT_CODEC_BUILD_TESTS=OFF
cmake --build build
cmake --install build --prefix /usr/local
```

The library is static. The headers compile as C99, C11, C17, C23, and C++.

## Usage

Include `<mqtt_codec/mqtt_codec.h>`. `include/mqtt_codec/mqtt.h` documents every type, setting, and callback.

### Set up a codec

Each Network Connection gets its own `mqtt_codec`, as a client or as a server. The settings hold the callbacks, and the codec keeps a pointer to them, so the settings must outlive the codec. Several codecs can share one settings struct. The context pointer is for the application.

```c
#include <mqtt_codec/mqtt_codec.h>

static mqtt_result on_topic_name(mqtt_codec *codec, const mqtt_byte *at, mqtt_int2 length, mqtt_int2 total) {
  /* A field can arrive in chunks. `at` points into the buffer given to mqtt_codec_decode. */
  connection *c = codec->context;
  return append_topic(c, at, length, total) ? MQTT_RESULT_DONE : mqtt_codec_fail(codec, MQTT_REASON_CODE_QUOTA_EXCEEDED, "no room");
}

static mqtt_result on_publish_end(mqtt_codec *codec) {
  /* Every field of codec->decoder.packet is final in the end callback. */
  const mqtt_publish_packet *publish = &codec->decoder.packet.body.publish;
  return deliver(codec->context, publish->flags.qos, publish->packet_identifier);
}

mqtt_codec_settings settings;
mqtt_codec_settings_init(&settings);
settings.maximum_packet_size = 64 * 1024;
settings.on_publish_topic_name = on_topic_name;
settings.on_publish_end = on_publish_end;

mqtt_codec codec;
mqtt_codec_init(&codec, MQTT_CODEC_MODE_SERVER, &settings, my_connection);
```

### Decode

Pass the bytes as they arrive from the network, in chunks of any size. The decoder keeps its place between calls, and it does not keep a pointer to the bytes after the call returns.

```c
mqtt_result result = mqtt_codec_decode(&codec, buffer, received);
if (result == MQTT_RESULT_CLOSE_CONNECTION) {
  /* A DISCONNECT, or a CONNACK that refused the connection, from the peer or from a callback. */
  close_connection();
} else if (result == MQTT_RESULT_ERROR) {
  /* codec.decoder.reason_code and codec.decoder.reason_string describe the error. */
  mqtt_message reply;
  if (mqtt_codec_error_reply(&codec, &reply)) {
    send_message(&codec, &reply);
  }
  close_connection();
}
```

After an error or a close, every later call returns the same result. The error reply is the one packet that the encoder still accepts. It is a CONNACK when a server has not sent its CONNACK, and otherwise an MQTT 5.0 DISCONNECT. `mqtt_codec_error_reply` returns 0 when there is no reply:

- On MQTT 3.1.1, a CONNACK exists only for a Reason Code that has an equivalent Connect Return Code. The decoder finds two: an unsupported Protocol Level and a rejected Client Identifier. A callback can set others with `mqtt_codec_fail`, for example 0x86 (Bad User Name or Password). After the CONNACK, MQTT 3.1.1 has no reply.
- The reply is larger than the peer's Maximum Packet Size.
- A callback already encoded a DISCONNECT or a CONNACK that refuses.

The codec applies each packet to its state before the end callback runs. So `on_connect_end` can encode the CONNACK, and `on_connack_end` sees the send quota from the CONNACK.

A client can send packets after its CONNECT and before the CONNACK arrives. A server that refuses the CONNECT must not process those packets. To refuse, encode the CONNACK in `on_connect_end`, and the decoder stops at the end of the CONNECT. A server that decides later must ignore the callbacks for the packets after the CONNECT until it sends the CONNACK.

### Encode

Describe the packet in an `mqtt_message`. Call `mqtt_codec_encode` with no buffer to get the size, then call it again with a buffer of that size. The encoder checks the message against the protocol and the peer's limits first. When it refuses a message, nothing changes.

```c
static int send_message(mqtt_codec *codec, const mqtt_message *message) {
  size_t length = 0;
  mqtt_byte *out;
  if (mqtt_codec_encode(codec, message, NULL, 0, &length) == MQTT_RESULT_ERROR) {
    return 0; /* codec->encoder.reason_code says why. */
  }
  out = malloc(length);
  if (mqtt_codec_encode(codec, message, out, length, &length) != MQTT_RESULT_DONE) {
    free(out);
    return 0;
  }
  write_all(out, length);
  free(out);
  return 1;
}

mqtt_message message = { 0 };
message.type = MQTT_PACKET_TYPE_PUBLISH;
message.body.publish.qos = 1;
message.body.publish.packet_identifier = 7;
message.body.publish.topic_name.data = (const mqtt_byte *)"sensors/1";
message.body.publish.topic_name.length = 9;
message.body.publish.payload.data = payload;
message.body.publish.payload.length = payload_length;
send_message(&codec, &message);
```

To send a large payload without a copy, set `payload.data` to NULL and keep `payload.length`. The encoder then writes everything except the payload, and the application sends the payload right after it.

The codec updates the connection state only when `mqtt_codec_encode` returns `MQTT_RESULT_DONE`. Encode each packet when it is about to go on the wire, in the order that it goes.

### Limits

The codec reads the limits from the CONNECT and CONNACK packets that pass through it:

- `codec.local_limits` holds what this side announced. The decoder enforces them.
- `codec.peer_limits` holds what the peer announced. The encoder enforces them.
- `codec.send_quota` is the number of QoS 1 and QoS 2 PUBLISH packets that this side can send before an acknowledgement.

To announce a limit, set the property in the CONNECT or CONNACK message. For example, a client that sets `receive_maximum` to 10 in its CONNECT makes its decoder reject an eleventh unacknowledged QoS 1 or QoS 2 PUBLISH with 0x93 (Receive Maximum exceeded).

`settings.maximum_packet_size` is the largest packet that the decoder accepts. When the CONNECT or CONNACK that this side sends announces a smaller Maximum Packet Size, the decoder uses that one.

## Build and test

The build needs CMake 3.21 or later. The library needs a C99 compiler, and the spec test suite also needs a C++17 compiler. The presets in `CMakePresets.json` cover the common builds:

| Preset | Build |
|---|---|
| `dev` | Debug, with AddressSanitizer and UndefinedBehaviorSanitizer |
| `release` | Optimized, with no sanitizers |
| `c-only` | The library and the C checks, with no C++ compiler |
| `libfuzzer` | The fuzz targets linked with libFuzzer |

```bash
cmake --preset dev
cmake --build --preset dev
ctest --preset dev
```

Each preset builds in `build/<preset>` and treats warnings as errors. `ctest` runs three tests:

- `tests_run`, the spec test suite. It uses [Catch2](https://github.com/catchorg/Catch2) v3, vendored in `tests/_catch`. `tests/spec/README.md` describes how the spec tests are organized, and the decisions where the specification leaves room.
- `c_smoke`, a C program that uses the codec through its public headers.
- `c_consumer`, which builds that program as a separate C-only project in three ways: `add_subdirectory`, `find_package`, and pkg-config. A C++ compiler is not available to it, so any step that needs C++ fails.

The build also compiles each public header on its own as C99, C11, C17, and C23, with `-pedantic-errors`.

Each spec test name includes the IDs of the normative statements it covers. This script checks that every statement has a test or a reason it does not apply:

```bash
python3 tests/spec/coverage/check.py
```

### Formatting

`.clang-format` defines the style. This script checks every C and C++ source, and `fix` reformats them:

```bash
tools/format.sh check
```

CI uses clang-format 21.1.8 (`pip install clang-format==21.1.8`). The clang-format in Xcode's toolchain gives the same output. Data tables that read better on a few lines sit between `/* clang-format off */` and `/* clang-format on */`.

### Fuzzing

There are two fuzz targets in `fuzz/`:

- `mqtt_codec_fuzz` decodes arbitrary bytes from 8 connection states. It decodes each input whole and in split calls, and requires the same result from both.
- `mqtt_codec_round_trip_fuzz` builds messages from arbitrary bytes and encodes them. The peer must decode each message that the encoder accepts, and report the same values.

The `dev` and `release` presets build them with a standalone driver that mutates built-in seeds, so they run with any compiler:

```bash
./build/dev/mqtt_codec_fuzz --iterations 1000000
```

When a check fails, the driver writes the input to `fuzz-crash.bin`. Pass a file to run it again: `./build/dev/mqtt_codec_fuzz fuzz-crash.bin`. Set `FUZZ_STATS=1` to print how many messages of each type the round-trip encoder accepted.

The `libfuzzer` preset builds them for coverage-guided fuzzing. It needs a clang that ships libFuzzer, and Apple clang does not. CI runs each target with libFuzzer on Linux.

## Make a change

A change to the codec must keep the core tenets. Before a change merges, CI runs these checks:

- The formatting check.
- The spec test suite with gcc and clang, on Linux and macOS, and the `c-only` build.
- The spec coverage script.
- Both fuzz targets, with libFuzzer.

A change to a protocol rule needs a test whose name includes the statement ID. When a statement does not apply to a codec, its coverage file gives the reason. A change that breaks the public API needs a new major version.

## Specifications

- [MQTT Version 5.0, OASIS Standard](https://docs.oasis-open.org/mqtt/mqtt/v5.0/mqtt-v5.0.html)
- [MQTT Version 3.1.1, OASIS Standard](https://docs.oasis-open.org/mqtt/mqtt/v3.1.1/mqtt-v3.1.1.html)

## License

See [LICENSE](LICENSE).
