# Specification tests

These tests check the codec against the MQTT 5.0 and MQTT 3.1.1 specifications. They use only the public API in `include/mqtt_codec/mqtt_codec.h`, so a refactor of the internals cannot break them.

## Layout

- `v5/<packet>.cpp`: MQTT 5.0 rules for one packet type, for both the decoder and the encoder.
- `v5/<topic>.cpp`: MQTT 5.0 rules that span packets, for example `data_types.cpp`, `flow_control.cpp`, and `topics.cpp`.
- `v311/<packet>.cpp` and `v311/<topic>.cpp`: the same for MQTT 3.1.1.
- `coverage/<version>-<area>.md`: every normative statement, with "tested" or the reason it does not apply to a codec. `coverage/check.py` checks that every statement has a row, and that every tested statement appears in a test name.
- `../codec/`: the API contract that the specifications do not define, for example chunked input and the result of a failed callback.

## Test names

A test name starts with the version, then the packet or topic, then the behavior. It ends with the IDs of the normative statements that it checks, if any:

```
v5 CONNECT: the server rejects a set reserved flag [MQTT-3.1.2-3]
v3.1.1 SUBSCRIBE: the server rejects a SUBSCRIBE with no topic filters [MQTT-3.8.3-3]
```

Tags name the version, the packet or topic, and the side under test: `[v5][connect][decoder]` or `[v311][publish][encoder]`.

## How to write a test

- Write expected bytes by hand from the specification, with the builders in `_support/bytes.h`. Never compute an expected value with the codec.
- Decode with `decode_checked`. It repeats the decode for every split of the input and checks that each split gives the same result. A decoder test therefore also checks chunked input.
- Compare the whole event list with `REQUIRE(result.events == std::vector<std::string>{...})`. The event formats are in `_support/recorder.h`.
- For a rejected input, check the result, the Reason Code, and the events that came before the error.
- Use the endpoints in `_support/harness.h` to start from a known connection state. They reach that state through the public API only.

## Decisions the specification leaves open

The specification names a Reason Code for most errors. For the rest, the codec follows these rules, and the tests expect them.

### Malformed Packet (0x81)

The decoder cannot read the packet as the specification describes it:

- Invalid fixed header flags, including PUBLISH QoS 3, and DUP set to 1 on a QoS 0 PUBLISH.
- Packet type 0.
- A Remaining Length or Property Length that does not match the content, or a field that runs past the end of the packet.
- A Variable Byte Integer longer than 4 bytes.
- On MQTT 5.0, a Variable Byte Integer not in the fewest bytes [MQTT-1.5.5-1]. MQTT 3.1.1 has no such rule, so its decoder accepts a padded Remaining Length. The Maximum Packet Size counts every length byte.
- Ill-formed UTF-8, an encoded U+0000, or an encoded surrogate (U+D800 to U+DFFF).
- A CONNECT flag combination that the specification forbids: the reserved bit set, Will QoS 3, or Will QoS or Will Retain set without the Will Flag.
- A property identifier that is unknown, or not allowed in the packet type.
- Reserved bits set in SUBSCRIBE Subscription Options, or in the CONNACK Acknowledge Flags.

### Protocol Error (0x82)

The decoder can read the packet, but the content is not allowed:

- A property that appears more than once, when it is not a User Property or a PUBLISH Subscription Identifier.
- A property value outside its range, for example a Receive Maximum of 0, or a byte property that must be 0 or 1.
- A packet in the wrong direction or the wrong connection state, for example a second CONNECT.
- A Packet Identifier of 0 where the packet needs one.
- A Reason Code that is not valid for the packet type, or that the specification reserves for the other sender. For example, only a server sends 0x10 (No matching subscribers) in a PUBACK or PUBREC.
- A Topic Name with a wildcard, or an empty Topic Name without a Topic Alias.
- A Topic Filter with a wildcard in the wrong place, an empty Topic Filter, or a Shared Subscription with an empty or invalid ShareName.
- A SUBSCRIBE or UNSUBSCRIBE with no Topic Filters, or a SUBACK or MQTT 5.0 UNSUBACK with no Reason Codes.
- Authentication Data without an Authentication Method, or an AUTH packet when the CONNECT had no Authentication Method.

### Specific Reason Codes

| Reason Code | Rule |
|---|---|
| 0x84 Unsupported Protocol Version | The Protocol Name is not "MQTT", or the Protocol Version is not 4 or 5. |
| 0x83 Implementation specific error | A callback returned an error without calling `mqtt_codec_fail`. |
| 0x8C Bad authentication method | An AUTH or CONNACK carries an Authentication Method different from the one in the CONNECT. |
| 0x93 Receive Maximum exceeded | More unacknowledged QoS 1 and QoS 2 PUBLISH packets than this side's Receive Maximum. |
| 0x94 Topic Alias invalid | A Topic Alias of 0, or above this side's Topic Alias Maximum. |
| 0x95 Packet too large | A packet larger than this side's Maximum Packet Size. |
| 0x99 Payload format invalid | With `validate_utf8_payloads` on, a payload that is not UTF-8 when its Payload Format Indicator is 1. |
| 0x9A Retain not supported | A PUBLISH with RETAIN set after the server announced Retain Available 0. |
| 0x9B QoS not supported | A PUBLISH with a QoS above the Maximum QoS that the server announced. |
| 0x9E Shared Subscriptions not supported | A Shared Subscription after the server announced Shared Subscription Available 0. |
| 0xA1 Subscription Identifiers not supported | A Subscription Identifier after the server announced Subscription Identifier Available 0. |
| 0xA2 Wildcard Subscriptions not supported | A wildcard Topic Filter after the server announced Wildcard Subscription Available 0. |

The encoder applies the same rules to outgoing messages, and reports the same Reason Code that the peer's decoder would report.

### MQTT 3.1.1

The codec reports MQTT 3.1.1 errors with the same MQTT 5.0 Reason Codes. A server can convert one to a Connect Return Code with `mqtt_reason_code_to_connect_return_code`.

- A zero-length Client Identifier with Clean Session 0 is error 0x85 (Client Identifier not valid), which converts to Connect Return Code 0x02. The decoder reports it at the last byte of the CONNECT, after it checks the rest of the packet. So a CONNECT that is also malformed gets no CONNACK [MQTT-3.1.4-1].
- A callback error comes from a field before the decoder reaches the end of the CONNECT. When the callback sets a code that has a CONNACK, the server can send it even if a later byte of that CONNECT is malformed. A streaming decoder cannot check bytes it has not read.
- A Password Flag without the User Name Flag is a Malformed Packet.
- Packet type 15 is a Protocol Error, because AUTH is an MQTT 5.0 packet.

### Callbacks

- A begin callback runs after the decoder reads the fixed header.
- A `properties_begin` callback runs whenever the packet contains a Property Length, including a Property Length of 0.
- A string, binary, or payload callback runs at least once for every field that the packet contains, including a field of zero length. It does not run for an absent field.
- An end callback runs after the last byte of the packet. The decoded fields in `decoder.packet` are final at that point.
- The decoder checks each chunk of a field before it delivers the chunk, and a property that the packet does not allow fails before its callback runs. When one call holds the whole field, a field that breaks a rule produces no event. When the field arrives over more than one call, the chunks before the bad byte can arrive first. An application acts on a field only after its chunks reach `total_length`.
- The codec applies a packet to its state before the end callback runs. An `on_connect_end` sees the CONNECTING state and the Protocol Version. An `on_connack_end` sees the CONNECTED state, or CLOSED after a refusal, and the new send quota. An ack's end callback sees the released send quota. An `on_disconnect_end` sees the CLOSED state. So a callback can encode a packet that depends on that state, such as the CONNACK in `on_connect_end`.
- A PUBLISH payload callback runs once with a length of 0 for an empty payload.

### Error offsets

When `mqtt_codec_decode` returns `MQTT_RESULT_ERROR`, `decoder.data_parsed` is the offset of the byte that caused the error. The tests assert these offsets:

- A fixed header error (packet type, flags, direction, connection state, or a PUBLISH limit): the first byte.
- A Remaining Length error: the byte that shows it. A fifth length byte fails at the fourth byte. On MQTT 5.0, a length that is not in the fewest bytes fails at its last byte. A server reads the version from the CONNECT after the length, so for a padded CONNECT length it fails at Protocol Version 5. A packet above the Maximum Packet Size fails at the last length byte.
- A value that breaks a rule: the last byte of the value. Examples are a Protocol Version, a reserved flag, a Packet Identifier of 0, a Reason Code, and a property value.
- A property identifier that is unknown, repeated, or not allowed: the last byte of the identifier.
- A length prefix larger than the bytes left: the last byte of the prefix.
- UTF-8, a wildcard, or a ShareName that breaks a rule: the first byte where the field can no longer be valid. A field that ends inside a UTF-8 character fails at its last byte.
- A field that is required and missing, or a field that runs past the end of the packet: the last byte of the packet.
- Bytes after the last field: the first extra byte.
- A callback that returns an error: the last byte that the decoder read before the callback.

## Connection state

The codec tracks one Network Connection from its own side. The rules below decide when a packet is valid. The decoder rejects a packet that breaks them with a Protocol Error (0x82). The encoder refuses to encode it, with the same Reason Code.

### Direction

| Packet | Client to server | Server to client |
|---|---|---|
| CONNECT | yes | no |
| CONNACK | no | yes |
| PUBLISH, PUBACK, PUBREC, PUBREL, PUBCOMP | yes | yes |
| SUBSCRIBE, UNSUBSCRIBE, PINGREQ | yes | no |
| SUBACK, UNSUBACK, PINGRESP | no | yes |
| DISCONNECT | yes | MQTT 5.0 only |
| AUTH | MQTT 5.0 only | MQTT 5.0 only |

A Reason Code that the specification lists for the other sender only is a Protocol Error. Examples: a server that receives DISCONNECT with 0x8E (Session taken over), a client that receives DISCONNECT with 0x04 (Disconnect with Will Message), and a client that sends AUTH with 0x00 (Success).

### States

1. **New.** The client must send CONNECT first, and the server must receive it first. Any other packet is a Protocol Error.
2. **Connecting.** CONNECT has passed, and CONNACK has not. An AUTH packet in this state must carry Reason Code 0x18 (Continue authentication).
   - The server decoder accepts any client packet except a second CONNECT, because a client can send packets before it receives CONNACK. After a CONNECT with an Authentication Method, the server decoder accepts only AUTH and DISCONNECT.
   - The client encoder follows the same rules.
   - The server encoder accepts only CONNACK, and AUTH when the CONNECT had an Authentication Method.
   - The client decoder accepts only CONNACK, and AUTH when the CONNECT had an Authentication Method.
3. **Connected.** A CONNACK with Reason Code 0x00 has passed. Every packet that the direction table allows is valid.
4. **Closed.** One of these happened:
   - A CONNACK with a Reason Code of 0x80 or more passed, in either direction.
   - A DISCONNECT passed, in either direction.
   - The decoder found an error.

   In this state, `mqtt_codec_decode` returns `MQTT_RESULT_CLOSE_CONNECTION` (or `MQTT_RESULT_ERROR` after an error) and consumes nothing. `mqtt_codec_encode` returns `MQTT_RESULT_ERROR` with a Protocol Error, with one exception below.

After the decoder finds an error, the encoder accepts one packet that reports it to the peer ([MQTT-4.13.1-1]):

- A server that has not sent its CONNACK can send a CONNACK with a non-zero Reason Code. When the rejected CONNECT had no valid Protocol Version, the CONNACK uses the MQTT 3.1.1 format, so the server can send return code 0x01. `codec.protocol_version` then reads 4.
- On MQTT 3.1.1, that CONNACK exists only for a Reason Code with an equivalent return code: 0x84 (0x01), 0x85 (0x02), 0x88 and 0x89 (0x03), 0x86 and 0x8C (0x04), and 0x87 and 0x8A (0x05). The decoder finds only 0x84 and 0x85. A callback can set the others. For any other error, the server closes the connection without a CONNACK [MQTT-3.1.4-1] [MQTT-3.2.2-6].
- Otherwise, on an MQTT 5.0 connection, either side can send a DISCONNECT with a Reason Code of 0x80 or more.
- There is no reply when it is larger than the peer's Maximum Packet Size [MQTT-3.1.2-24] [MQTT-3.2.2-15], or when a callback already encoded a DISCONNECT or a CONNACK that refuses.

The decoder returns `MQTT_RESULT_CLOSE_CONNECTION` right after it reads a whole DISCONNECT, or a whole CONNACK that refuses the connection. `decoder.data_parsed` is then the offset after that packet. It also returns `MQTT_RESULT_CLOSE_CONNECTION` right after a callback that encoded one of those packets. `decoder.data_parsed` is then the offset after the last byte that the decoder read.

`mqtt_codec_fail` stores 0x80 for a Reason Code below 0x80 or above 0xFF, because an error needs a Reason Code of 0x80 or more.

### Announced limits

Each side announces limits in its CONNECT or CONNACK. The codec records the limits it sends in `local_limits`, and the decoder enforces them. The codec records the limits it receives in `peer_limits`, and the encoder enforces them. A limit that a packet does not announce takes the default from the specification.

| Limit | Default | Decoder error | Encoder error |
|---|---|---|---|
| Receive Maximum | 65,535 | 0x93 | 0x93 |
| Maximum Packet Size | No limit (`settings.maximum_packet_size` also caps the decoder) | 0x95 | 0x95 |
| Topic Alias Maximum | 0 | 0x94 | 0x94 |
| Maximum QoS (CONNACK only) | 2 | 0x9B | 0x9B |
| Retain Available (CONNACK only) | 1 | 0x9A | 0x9A |
| Wildcard Subscription Available (CONNACK only) | 1 | 0xA2 | 0xA2 |
| Subscription Identifier Available (CONNACK only) | 1 | 0xA1 | 0xA1 |
| Shared Subscription Available (CONNACK only) | 1 | 0x9E | 0x9E |

Flow control applies to MQTT 5.0 only:

- The decoder counts each QoS 1 and QoS 2 PUBLISH it receives. It releases one count when the encoder sends a PUBACK, a PUBCOMP, or a PUBREC with a Reason Code of 0x80 or more. A PUBLISH beyond the Receive Maximum is error 0x93.
- The encoder starts with a send quota equal to the peer's Receive Maximum. Each QoS 1 or QoS 2 PUBLISH it encodes uses one. The decoder returns one for each PUBACK, PUBCOMP, or PUBREC with a Reason Code of 0x80 or more. A QoS 1 or QoS 2 PUBLISH with no quota left is error 0x93.

Other rules that depend on the CONNECT:

- Request Problem Information 0: a client that sent it rejects a Reason String or User Property in any packet other than PUBLISH, CONNACK, and DISCONNECT. The server encoder refuses to send one.
- Request Response Information: Response Information in a CONNACK is a Protocol Error unless the CONNECT asked for it with the value 1.
- Clean Start: a server must not send Session Present 1 after a CONNECT with Clean Start 1 [MQTT-3.2.2-1]. A client of either version rejects it as a Protocol Error. MQTT 5.0 says so in [MQTT-3.2.2-4]. MQTT 3.1.1 lets a client choose when Session Present is not what it expected, but that text covers a client that has a session. A client that sent Clean Session 1 has none, so the CONNACK breaks [MQTT-3.2.2-1], and [MQTT-4.8.0-1] closes the connection.
- Session Expiry Interval: when the CONNECT had none, or had 0, a client DISCONNECT with a non-zero Session Expiry Interval is a Protocol Error. A server DISCONNECT with any Session Expiry Interval is a Protocol Error.
- Authentication Method: when the CONNECT had one, every AUTH and a successful CONNACK must carry the same one. A missing method is a Protocol Error. A different method is error 0x8C. The codec compares a hash of the method, because it does not store the bytes. When the CONNECT had no Authentication Method, an AUTH packet, or an Authentication Method in the CONNACK, is a Protocol Error.
- Topic Alias: an empty Topic Name needs a Topic Alias. A Topic Alias of 0, or above `local_limits.topic_alias_maximum`, is error 0x94. The application keeps the map from alias to topic, so it also rejects an alias that no earlier PUBLISH set (0x82, section 3.3.4). Tracking set aliases would need state that grows with the Topic Alias Maximum.
- A PUBLISH from a client must not contain a Subscription Identifier.
- Enhanced authentication takes turns [MQTT-4.12.0-3]. After the CONNECT, the server sends AUTH 0x18 or the CONNACK, and the client answers each AUTH 0x18 with one AUTH 0x18. After the CONNACK, only the client starts an exchange, with AUTH 0x19 [MQTT-4.12.1-1]. The server answers with AUTH 0x18 or ends it with AUTH 0x00. An AUTH out of turn is a Protocol Error.
- A CONNACK that accepts the connection must fit the CONNECT. After an empty Client Identifier it must carry an Assigned Client Identifier [MQTT-3.2.2-16]. Its Maximum QoS must be at least the Will QoS [MQTT-3.2.2-12], and Retain Available 0 is not allowed after Will Retain 1 [MQTT-3.2.2-13]. Both sides treat a mismatch as a Protocol Error. A server that cannot support the Will refuses with 0x9B or 0x9A.

## Encoder output

- The encoder writes the shortest form that the specification allows.
  - PUBACK, PUBREC, PUBREL, and PUBCOMP with Reason Code 0x00 and no properties have a Remaining Length of 2.
  - With another Reason Code and no properties, they have a Remaining Length of 3, with no Property Length.
  - DISCONNECT with Reason Code 0x00 and no properties has a Remaining Length of 0.
  - With another Reason Code and no properties, it has a Remaining Length of 1.
  - AUTH always carries an Authentication Method, so it always has a Reason Code and properties.
- A NULL properties pointer and an empty `mqtt_properties` both encode a Property Length of 0 where the packet needs one.
- On an MQTT 3.1.1 connection, a message with a non-NULL properties pointer is a Protocol Error. So are Reason Codes in an UNSUBACK, a Reason Code other than 0x00 in an acknowledgement or a DISCONNECT, and the MQTT 5.0 Subscription Options (a Malformed Packet).
- A value that no Variable Byte Integer can hold, such as a Subscription Identifier above 268,435,455, is a Malformed Packet. A packet with a Remaining Length above 268,435,455 is error 0x95.
- Properties appear in increasing order of identifier. Subscription Identifiers and User Properties appear in array order at their place in that sequence.
