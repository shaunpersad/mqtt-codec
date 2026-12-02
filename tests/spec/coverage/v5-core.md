# MQTT 5.0 coverage: data types, fixed header, properties, PINGREQ, and errors

The tests are in `v5/data_types.cpp`, `v5/fixed_header.cpp`, `v5/properties.cpp`, and `v5/ping.cpp`. Tests in `v5/connect.cpp` also name MQTT-1.5.4-1, MQTT-1.5.4-2, MQTT-1.5.4-3, MQTT-2.1.3-1, and MQTT-2.2.2-1.

MQTT-2.2.1-3 to MQTT-2.2.1-6 have two parts. The codec checks that a Packet Identifier is not 0, in the decoder and the encoder. The application allocates identifiers and matches each acknowledgement to its request, because that needs session state.

MQTT-4.13.1-1 and MQTT-4.13.2-1 ask a side to close the Network Connection. The codec cannot close a socket. The tests check that the decoder returns `MQTT_RESULT_ERROR` or `MQTT_RESULT_CLOSE_CONNECTION` and that the connection state becomes `MQTT_CODEC_CONNECTION_STATE_CLOSED`.

| Statement | Status |
|---|---|
| MQTT-1.5.4-1 | tested |
| MQTT-1.5.4-2 | tested |
| MQTT-1.5.4-3 | tested |
| MQTT-1.5.5-1 | tested |
| MQTT-1.5.7-1 | tested |
| MQTT-2.1.3-1 | tested |
| MQTT-2.2.1-2 | tested |
| MQTT-2.2.1-3 | tested |
| MQTT-2.2.1-4 | tested |
| MQTT-2.2.1-5 | tested |
| MQTT-2.2.1-6 | tested |
| MQTT-2.2.2-1 | tested |
| MQTT-3.12.4-1 | n/a: The application sends the PINGRESP. The decoder reports each PINGREQ, and the encoder encodes the PINGRESP. |
| MQTT-4.1.0-1 | n/a: Session state belongs to the application. |
| MQTT-4.1.0-2 | n/a: Session state and the Session Expiry Interval timer belong to the application. |
| MQTT-4.2.0-1 | n/a: The transport belongs to the application. The statement list in the specification gives this ID to a Session State rule, which also belongs to the application. |
| MQTT-4.2-1 | n/a: The transport belongs to the application. The specification uses this short ID for the rule that the transport is an ordered, lossless stream of bytes. |
| MQTT-4.13.1-1 | tested |
| MQTT-4.13.2-1 | tested |
| MQTT-6.0.0-1 | n/a: WebSocket framing belongs to the application. |
| MQTT-6.0.0-2 | n/a: WebSocket framing belongs to the application. The decoder accepts input split at any byte. |
| MQTT-6.0.0-3 | n/a: The WebSocket handshake belongs to the application. |
| MQTT-6.0.0-4 | n/a: The WebSocket handshake belongs to the application. |
