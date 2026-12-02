# MQTT 3.1.1 coverage

This file covers every MQTT 3.1.1 statement. The tests live in `tests/spec/v311/`. Their names start with "v3.1.1 ".

The statement IDs follow Appendix B of the MQTT 3.1.1 specification. The specification prints one ID with a typo, `[MQTT-3.1.2.7]`, and the list uses `MQTT-3.1.2-7`. It also labels the SUBSCRIBE Requested QoS rule `[MQTT-3-8.3-4]`. That label is not in the ID list, but the tests in `subscribe.cpp` carry it.

| Statement | Status |
|---|---|
| MQTT-1.5.3-1 | tested |
| MQTT-1.5.3-2 | tested |
| MQTT-1.5.3-3 | tested |
| MQTT-2.2.2-1 | tested |
| MQTT-2.2.2-2 | tested |
| MQTT-2.3.1-1 | tested |
| MQTT-2.3.1-2 | n/a: The application assigns Packet Identifiers and tracks which ones are in use. |
| MQTT-2.3.1-3 | n/a: The application reuses a Packet Identifier after the acknowledgement. |
| MQTT-2.3.1-4 | n/a: The application assigns and reuses Packet Identifiers on the server side too. |
| MQTT-2.3.1-5 | tested |
| MQTT-2.3.1-6 | n/a: The application matches each acknowledgement to its PUBLISH. The codec encodes and decodes the Packet Identifier. |
| MQTT-2.3.1-7 | n/a: The application matches each SUBACK and UNSUBACK to its request. The codec encodes and decodes the Packet Identifier. |
| MQTT-3.1.0-1 | tested |
| MQTT-3.1.0-2 | tested |
| MQTT-3.1.2-1 | tested |
| MQTT-3.1.2-2 | tested |
| MQTT-3.1.2-3 | tested |
| MQTT-3.1.2-4 | n/a: Session state belongs to the application. The decoder reports Clean Session. |
| MQTT-3.1.2-5 | n/a: Session state belongs to the application. |
| MQTT-3.1.2-6 | n/a: Session state belongs to the application. |
| MQTT-3.1.2-7 | n/a: Retained messages belong to the application. The specification prints this ID as `[MQTT-3.1.2.7]`. |
| MQTT-3.1.2-8 | n/a: Will storage and publication belong to the application. |
| MQTT-3.1.2-9 | tested |
| MQTT-3.1.2-10 | n/a: Will storage belongs to the application. |
| MQTT-3.1.2-11 | tested |
| MQTT-3.1.2-12 | n/a: Will publication belongs to the application. |
| MQTT-3.1.2-13 | tested |
| MQTT-3.1.2-14 | tested |
| MQTT-3.1.2-15 | tested |
| MQTT-3.1.2-16 | n/a: Will publication belongs to the application. The decoder reports Will Retain. |
| MQTT-3.1.2-17 | n/a: Will publication belongs to the application. The decoder reports Will Retain. |
| MQTT-3.1.2-18 | tested |
| MQTT-3.1.2-19 | tested |
| MQTT-3.1.2-20 | tested |
| MQTT-3.1.2-21 | tested |
| MQTT-3.1.2-22 | tested |
| MQTT-3.1.2-23 | n/a: Keep Alive timers belong to the application. |
| MQTT-3.1.2-24 | n/a: Keep Alive timers belong to the application. The decoder reports the Keep Alive. |
| MQTT-3.1.3-1 | tested |
| MQTT-3.1.3-2 | n/a: The application uses the Client Identifier to find session state. |
| MQTT-3.1.3-3 | tested |
| MQTT-3.1.3-4 | tested |
| MQTT-3.1.3-5 | tested |
| MQTT-3.1.3-6 | n/a: The application assigns a Client Identifier. The decoder accepts a zero-length one with Clean Session 1. |
| MQTT-3.1.3-7 | tested |
| MQTT-3.1.3-8 | tested |
| MQTT-3.1.3-9 | tested |
| MQTT-3.1.3-10 | tested |
| MQTT-3.1.3-11 | tested |
| MQTT-3.1.4-1 | tested |
| MQTT-3.1.4-2 | n/a: The application knows which Clients are connected. |
| MQTT-3.1.4-3 | n/a: Session state belongs to the application. |
| MQTT-3.1.4-4 | tested |
| MQTT-3.1.4-5 | tested |
| MQTT-3.2.0-1 | tested |
| MQTT-3.2.2-1 | tested |
| MQTT-3.2.2-2 | n/a: The application knows whether it has session state. The codec encodes and decodes Session Present. |
| MQTT-3.2.2-3 | n/a: The application knows whether it has session state. The codec encodes and decodes Session Present. |
| MQTT-3.2.2-4 | tested |
| MQTT-3.2.2-5 | tested |
| MQTT-3.2.2-6 | tested |
| MQTT-3.3.1-1 | n/a: The application decides when a PUBLISH is a redelivery. The codec encodes and decodes the DUP flag. |
| MQTT-3.3.1-2 | tested |
| MQTT-3.3.1-3 | n/a: The application decides when a PUBLISH is a redelivery. |
| MQTT-3.3.1-4 | tested |
| MQTT-3.3.1-5 | n/a: Retained messages belong to the application. |
| MQTT-3.3.1-6 | n/a: Retained messages belong to the application. |
| MQTT-3.3.1-7 | n/a: Retained messages belong to the application. |
| MQTT-3.3.1-8 | n/a: Retained messages belong to the application. The codec encodes the RETAIN flag that the application sets. |
| MQTT-3.3.1-9 | n/a: Message routing belongs to the application. |
| MQTT-3.3.1-10 | n/a: Retained messages belong to the application. |
| MQTT-3.3.1-11 | n/a: Retained messages belong to the application. |
| MQTT-3.3.1-12 | n/a: Retained messages belong to the application. |
| MQTT-3.3.2-1 | tested |
| MQTT-3.3.2-2 | tested |
| MQTT-3.3.2-3 | n/a: Subscription matching belongs to the application. |
| MQTT-3.3.4-1 | n/a: The application sends the acknowledgement for each QoS. |
| MQTT-3.3.5-1 | n/a: Message routing belongs to the application. |
| MQTT-3.3.5-2 | n/a: Authorization belongs to the application. |
| MQTT-3.6.1-1 | tested |
| MQTT-3.8.1-1 | tested |
| MQTT-3.8.3-1 | tested |
| MQTT-3.8.3-2 | n/a: The application decides whether to support wildcards and answers with SUBACK 0x80. MQTT 3.1.1 announces no capability that the codec could enforce. |
| MQTT-3.8.3-3 | tested |
| MQTT-3.8.4-1 | n/a: The application sends the SUBACK. |
| MQTT-3.8.4-2 | n/a: The application copies the Packet Identifier into the SUBACK. |
| MQTT-3.8.4-3 | n/a: Subscription state belongs to the application. |
| MQTT-3.8.4-4 | n/a: Subscription state belongs to the application. |
| MQTT-3.8.4-5 | n/a: The application builds one return code for each Topic Filter. |
| MQTT-3.8.4-6 | n/a: Message routing belongs to the application. |
| MQTT-3.9.3-1 | n/a: The application orders the return codes. The codec writes them in array order and reports them in wire order. |
| MQTT-3.9.3-2 | tested |
| MQTT-3.10.1-1 | tested |
| MQTT-3.10.3-1 | tested |
| MQTT-3.10.3-2 | tested |
| MQTT-3.10.4-1 | n/a: Subscription state belongs to the application. |
| MQTT-3.10.4-2 | n/a: Subscription state belongs to the application. |
| MQTT-3.10.4-3 | n/a: Message delivery belongs to the application. |
| MQTT-3.10.4-4 | n/a: The application sends the UNSUBACK with the Packet Identifier of the UNSUBSCRIBE. |
| MQTT-3.10.4-5 | n/a: The application sends the UNSUBACK. |
| MQTT-3.10.4-6 | n/a: The application sends one UNSUBACK for each UNSUBSCRIBE. |
| MQTT-3.12.4-1 | n/a: The application sends the PINGRESP. |
| MQTT-3.14.1-1 | tested |
| MQTT-3.14.4-1 | tested |
| MQTT-3.14.4-2 | tested |
| MQTT-3.14.4-3 | n/a: Will handling belongs to the application. |
| MQTT-4.1.0-1 | n/a: Session state belongs to the application. |
| MQTT-4.1.0-2 | n/a: Session state belongs to the application. |
| MQTT-4.3.1-1 | tested |
| MQTT-4.3.2-1 | n/a: The QoS 1 delivery protocol belongs to the application. The codec encodes the QoS and DUP flags that it sets. |
| MQTT-4.3.2-2 | n/a: The QoS 1 delivery protocol belongs to the application. |
| MQTT-4.3.3-1 | n/a: The QoS 2 delivery protocol belongs to the application. |
| MQTT-4.3.3-2 | n/a: The QoS 2 delivery protocol belongs to the application. |
| MQTT-4.4.0-1 | n/a: Message retry belongs to the application. |
| MQTT-4.5.0-1 | n/a: Message routing belongs to the application. |
| MQTT-4.5.0-2 | n/a: The application sends the acknowledgements. |
| MQTT-4.6.0-1 | n/a: Message ordering belongs to the application. |
| MQTT-4.6.0-2 | n/a: Message ordering belongs to the application. |
| MQTT-4.6.0-3 | n/a: Message ordering belongs to the application. |
| MQTT-4.6.0-4 | n/a: Message ordering belongs to the application. |
| MQTT-4.6.0-5 | n/a: Message ordering belongs to the application. |
| MQTT-4.6.0-6 | n/a: Message ordering belongs to the application. |
| MQTT-4.7.1-1 | tested |
| MQTT-4.7.1-2 | tested |
| MQTT-4.7.1-3 | tested |
| MQTT-4.7.2-1 | n/a: Subscription matching belongs to the application. |
| MQTT-4.7.3-1 | tested |
| MQTT-4.7.3-2 | tested |
| MQTT-4.7.3-3 | tested |
| MQTT-4.7.3-4 | n/a: Subscription matching belongs to the application. The decoder reports the bytes of a topic unchanged. |
| MQTT-4.8.0-1 | tested |
| MQTT-4.8.0-2 | n/a: Transient errors happen in the application. The result of a failed callback is part of the API contract in tests/codec. |
| MQTT-6.0.0-1 | n/a: WebSocket framing belongs to the application. |
| MQTT-6.0.0-2 | tested |
| MQTT-6.0.0-3 | n/a: WebSocket framing belongs to the application. |
| MQTT-6.0.0-4 | n/a: WebSocket framing belongs to the application. |
| MQTT-7.0.0-1 | n/a: A conformance target for a whole Server, not for a codec. |
| MQTT-7.0.0-2 | n/a: A conformance target for a whole implementation, not for a codec. |
| MQTT-7.1.1-1 | n/a: Network I/O belongs to the application. |
| MQTT-7.1.2-1 | n/a: Network I/O belongs to the application. |
