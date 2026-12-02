# mqtt-codec

mqtt-codec is a streaming encoder and decoder for MQTT 3.1.1 and MQTT 5.0, written in C99. It turns bytes from a network connection into callbacks, and it turns packet descriptions into bytes. It enforces every rule of the MQTT wire protocol that a codec can check. It does not open sockets, run timers, or store sessions.

## Status

The project is under active development and has no release yet. The public API can change without notice.

## Core tenets

These rules guide every design decision. A change that breaks one of them needs a strong reason.

1. **Stream byte by byte.** The decoder is a state machine that consumes one byte at a time. Input can arrive in chunks of any size, split at any byte. The decoder produces the same callbacks for every split of the same bytes. The decoder never buffers a whole packet.

2. **Allocate nothing, copy nothing.** The caller owns all memory. The codec struct holds all decoder and encoder state. The decoder passes the caller pointers into the caller's own input buffer. The encoder writes into a buffer that the caller supplies. A PUBLISH payload can stay outside that buffer, so the caller can send a large payload without a copy.

3. **Report values through callbacks.** The decoder calls a callback for each field, in wire order. A string or binary field can arrive as more than one chunk, and each chunk carries the full length of the field. The caller sets only the callbacks it needs. A callback that returns anything other than `MQTT_RESULT_DONE` stops decoding with an error.

4. **Be strict and specific.** The codec rejects every input that the specification calls malformed or a protocol error. Each rejection sets the MQTT reason code that the specification names, and a short reason string. The encoder applies the same rules to outgoing packets, so the codec never sends a packet that a strict peer must reject.

5. **Support MQTT 3.1.1 and MQTT 5.0 in one codec.** The CONNECT packet selects the protocol version (4 for 3.1.1, 5 for 5.0). Every later packet follows the rules of that version. The codec does not support MQTT 3.1 (protocol name `MQIsdp`).

6. **Know the role and the connection state.** A codec runs as a client or as a server. It rejects packets that travel in the wrong direction, and packets that arrive in the wrong connection state. Examples are a second CONNECT, or a PUBLISH before the CONNACK.

7. **Enforce the limits that each side announces.** The codec records the limits that it sends to the peer: Receive Maximum, Maximum Packet Size, and Topic Alias Maximum. The decoder enforces them on incoming packets. The codec also records the limits and capabilities that the peer announces. The encoder enforces them on outgoing packets.

8. **Stay small and portable.** The code is C99 with no dependencies outside the C standard library. Small layers build on each other. Data type codecs (integers, variable byte integers, binary data, UTF-8 strings, string pairs) make up the property codec. The data type codecs and the property codec make up the packet codecs.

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
- Subscription matching and message routing.

## Usage

The API is under construction. See `src/mqtt.h` for the current types and `src/mqtt_codec.h` for the entry points.

## Build and test

The build needs CMake 3.15 or later and a C99 and C++17 compiler.

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build
./build/tests/tests_run
```

The tests use [Catch2](https://github.com/catchorg/Catch2) v2, vendored in `tests/_catch`.

## Specifications

- [MQTT Version 5.0, OASIS Standard](https://docs.oasis-open.org/mqtt/mqtt/v5.0/mqtt-v5.0.html)
- [MQTT Version 3.1.1, OASIS Standard](https://docs.oasis-open.org/mqtt/mqtt/v3.1.1/mqtt-v3.1.1.html)

## License

See [LICENSE](LICENSE).
