# MQTT 5.0 coverage: PUBLISH, acknowledgements, and flow control

This file covers PUBLISH, PUBACK, PUBREC, PUBREL, PUBCOMP, the QoS delivery protocols, message delivery retry, message receipt, message ordering, and flow control. It also covers the CONNECT and CONNACK statements about what each side may send under the limits the other side announced. The tests are in `v5/publish.cpp`, `v5/acks.cpp`, and `v5/flow_control.cpp`.

| Statement | Status |
|---|---|
| MQTT-3.1.2-24 | tested |
| MQTT-3.1.2-25 | tested |
| MQTT-3.1.2-26 | tested |
| MQTT-3.1.2-27 | tested |
| MQTT-3.2.2-9 | n/a: The application decides which QoS levels it supports and sets Maximum QoS in the CONNACK. |
| MQTT-3.2.2-10 | tested |
| MQTT-3.2.2-11 | tested |
| MQTT-3.2.2-12 | n/a: The application decides which Will QoS it supports and picks the CONNACK Reason Code. |
| MQTT-3.2.2-13 | n/a: The application decides whether it supports retained messages and picks the CONNACK Reason Code. |
| MQTT-3.2.2-14 | tested |
| MQTT-3.2.2-15 | tested |
| MQTT-3.2.2-16 | n/a: The application assigns Client Identifiers and tracks sessions. |
| MQTT-3.2.2-17 | tested |
| MQTT-3.2.2-18 | tested |
| MQTT-3.2.2-19 | tested |
| MQTT-3.2.2-20 | tested |
| MQTT-3.3.1-1 | tested |
| MQTT-3.3.1-2 | tested |
| MQTT-3.3.1-3 | n/a: The application decides when a PUBLISH is a retransmission. The codec encodes the DUP flag it is given. |
| MQTT-3.3.1-4 | tested |
| MQTT-3.3.1-5 | n/a: Retained message storage belongs to the application. The codec decodes and encodes the RETAIN flag. |
| MQTT-3.3.1-6 | n/a: Retained message storage belongs to the application. The codec decodes and encodes the RETAIN flag. |
| MQTT-3.3.1-7 | n/a: Retained message storage belongs to the application. The codec decodes and encodes the RETAIN flag. |
| MQTT-3.3.1-8 | n/a: Retained message storage belongs to the application. The codec decodes and encodes the RETAIN flag. |
| MQTT-3.3.1-9 | n/a: Retained message storage belongs to the application. The codec decodes and encodes the RETAIN flag. |
| MQTT-3.3.1-10 | n/a: Retained message storage belongs to the application. The codec decodes and encodes the RETAIN flag. |
| MQTT-3.3.1-11 | n/a: Retained message storage belongs to the application. The codec decodes and encodes the RETAIN flag. |
| MQTT-3.3.1-12 | n/a: Retained message storage belongs to the application. The codec decodes and encodes the RETAIN flag. |
| MQTT-3.3.1-13 | n/a: Retained message storage belongs to the application. The codec decodes and encodes the RETAIN flag. |
| MQTT-3.3.2-1 | tested |
| MQTT-3.3.2-2 | tested |
| MQTT-3.3.2-3 | n/a: Subscription matching belongs to the application. |
| MQTT-3.3.2-4 | n/a: Forwarding belongs to the application. The codec decodes and encodes this property byte for byte. |
| MQTT-3.3.2-5 | n/a: Message expiry belongs to the application, because the codec has no clock or message store. |
| MQTT-3.3.2-6 | n/a: Message expiry belongs to the application, because the codec has no clock or message store. |
| MQTT-3.3.2-7 | n/a: The application keeps the Topic Alias map. The codec keeps no map, and a new codec starts with none. |
| MQTT-3.3.2-8 | tested |
| MQTT-3.3.2-9 | tested |
| MQTT-3.3.2-10 | tested |
| MQTT-3.3.2-11 | tested |
| MQTT-3.3.2-12 | tested |
| MQTT-3.3.2-13 | tested |
| MQTT-3.3.2-14 | tested |
| MQTT-3.3.2-15 | n/a: Forwarding belongs to the application. The codec decodes and encodes this property byte for byte. |
| MQTT-3.3.2-16 | n/a: Forwarding belongs to the application. The codec decodes and encodes this property byte for byte. |
| MQTT-3.3.2-17 | n/a: Forwarding belongs to the application. The codec decodes and encodes this property byte for byte. |
| MQTT-3.3.2-18 | n/a: Forwarding belongs to the application. The codec decodes and encodes this property byte for byte. |
| MQTT-3.3.2-19 | tested |
| MQTT-3.3.2-20 | n/a: Forwarding belongs to the application. The codec decodes and encodes this property byte for byte. |
| MQTT-3.3.4-1 | n/a: The application sends the acknowledgement for each QoS. The codec encodes it. |
| MQTT-3.3.4-2 | n/a: Subscription matching and delivery belong to the application. |
| MQTT-3.3.4-3 | n/a: Subscription matching belongs to the application. The codec decodes and encodes Subscription Identifiers. |
| MQTT-3.3.4-4 | n/a: Subscription matching belongs to the application. The codec decodes and encodes Subscription Identifiers. |
| MQTT-3.3.4-5 | n/a: Subscription matching belongs to the application. The codec decodes and encodes Subscription Identifiers. |
| MQTT-3.3.4-6 | tested |
| MQTT-3.3.4-7 | tested |
| MQTT-3.3.4-8 | tested |
| MQTT-3.3.4-9 | tested |
| MQTT-3.3.4-10 | tested |
| MQTT-3.4.2-1 | tested |
| MQTT-3.4.2-2 | tested |
| MQTT-3.4.2-3 | tested |
| MQTT-3.5.2-1 | tested |
| MQTT-3.5.2-2 | tested |
| MQTT-3.5.2-3 | tested |
| MQTT-3.6.1-1 | tested |
| MQTT-3.6.2-1 | tested |
| MQTT-3.6.2-2 | tested |
| MQTT-3.6.2-3 | tested |
| MQTT-3.7.2-1 | tested |
| MQTT-3.7.2-2 | tested |
| MQTT-3.7.2-3 | tested |
| MQTT-4.3.1-1 | tested |
| MQTT-4.3.2-1 | n/a: Packet Identifier allocation belongs to the application. |
| MQTT-4.3.2-2 | tested |
| MQTT-4.3.2-3 | n/a: The application keeps unacknowledged messages in its session state. |
| MQTT-4.3.2-4 | n/a: The application sends the PUBACK. The codec encodes the Packet Identifier it is given. |
| MQTT-4.3.2-5 | tested |
| MQTT-4.3.3-1 | n/a: Packet Identifier allocation belongs to the application. |
| MQTT-4.3.3-2 | tested |
| MQTT-4.3.3-3 | n/a: The application keeps unacknowledged messages in its session state. |
| MQTT-4.3.3-4 | n/a: The application sends the PUBREL. The codec encodes the Packet Identifier it is given. |
| MQTT-4.3.3-5 | n/a: The application keeps unacknowledged PUBREL packets in its session state. |
| MQTT-4.3.3-6 | n/a: Retransmission belongs to the application. |
| MQTT-4.3.3-7 | n/a: Message expiry belongs to the application. |
| MQTT-4.3.3-8 | n/a: The application sends the PUBREC. The codec encodes the Packet Identifier it is given. |
| MQTT-4.3.3-9 | tested |
| MQTT-4.3.3-10 | n/a: Duplicate detection and onward delivery belong to the application. |
| MQTT-4.3.3-11 | n/a: The application sends the PUBCOMP. The codec encodes the Packet Identifier it is given. |
| MQTT-4.3.3-12 | tested |
| MQTT-4.3.3-13 | n/a: Message expiry and the acknowledgement sequence belong to the application. |
| MQTT-4.4.0-1 | n/a: Retransmission belongs to the application. |
| MQTT-4.4.0-2 | tested |
| MQTT-4.5.0-1 | n/a: Session state and subscriptions belong to the application. |
| MQTT-4.5.0-2 | n/a: The application sends the acknowledgements. The codec encodes them at any send quota. |
| MQTT-4.6.0-1 | n/a: Message ordering belongs to the application, which chooses the order of encode calls. |
| MQTT-4.6.0-2 | n/a: Message ordering belongs to the application, which chooses the order of encode calls. |
| MQTT-4.6.0-3 | n/a: Message ordering belongs to the application, which chooses the order of encode calls. |
| MQTT-4.6.0-4 | n/a: Message ordering belongs to the application, which chooses the order of encode calls. |
| MQTT-4.6.0-5 | n/a: Message ordering and routing belong to the application. |
| MQTT-4.6.0-6 | n/a: Message ordering and routing belong to the application. |
| MQTT-4.9.0-1 | tested |
| MQTT-4.9.0-2 | tested |
| MQTT-4.9.0-3 | tested |
