# MQTT 5.0 coverage: SUBSCRIBE, SUBACK, UNSUBSCRIBE, UNSUBACK, topics, and subscriptions

The tests are in `v5/subscribe.cpp`, `v5/suback.cpp`, `v5/unsubscribe.cpp`, `v5/unsuback.cpp`, `v5/topics.cpp`, and `v5/shared_subscriptions.cpp`.

The codec does not store SUBSCRIBE or UNSUBSCRIBE packets, so it cannot compare an acknowledgement with the request. It checks that each SUBACK and UNSUBACK has at least one Reason Code, and that each Reason Code is valid for the packet type.

| Statement | Status |
|---|---|
| MQTT-3.8.1-1 | tested |
| MQTT-3.8.3-1 | tested |
| MQTT-3.8.3-2 | tested |
| MQTT-3.8.3-3 | n/a: Message forwarding belongs to the application. The decoder reports the No Local option. |
| MQTT-3.8.3-4 | tested |
| MQTT-3.8.3-5 | tested |
| MQTT-3.8.4-1 | n/a: The application decides when to send a SUBACK. |
| MQTT-3.8.4-2 | n/a: The application chooses the SUBACK Packet Identifier. The codec does not store SUBSCRIBE packets. |
| MQTT-3.8.4-3 | n/a: Subscription storage belongs to the application. |
| MQTT-3.8.4-4 | n/a: Retained messages and subscription storage belong to the application. |
| MQTT-3.8.4-5 | n/a: Subscription processing belongs to the application. The decoder reports each pair in order. |
| MQTT-3.8.4-6 | n/a: The codec does not store SUBSCRIBE packets, so it cannot count their pairs. It requires at least one Reason Code. |
| MQTT-3.8.4-7 | tested |
| MQTT-3.8.4-8 | n/a: The application chooses the QoS of each message that it forwards. |
| MQTT-3.9.2-1 | tested |
| MQTT-3.9.2-2 | tested |
| MQTT-3.9.3-1 | tested |
| MQTT-3.9.3-2 | tested |
| MQTT-3.10.1-1 | tested |
| MQTT-3.10.3-1 | tested |
| MQTT-3.10.3-2 | tested |
| MQTT-3.10.4-1 | n/a: Subscription storage belongs to the application. |
| MQTT-3.10.4-2 | n/a: Message delivery belongs to the application. |
| MQTT-3.10.4-3 | n/a: Message delivery belongs to the application. |
| MQTT-3.10.4-4 | n/a: The application decides when to send an UNSUBACK. |
| MQTT-3.10.4-5 | n/a: The application decides when to send an UNSUBACK. |
| MQTT-3.10.4-6 | n/a: Subscription processing belongs to the application. The decoder reports each Topic Filter in order. |
| MQTT-3.11.2-1 | tested |
| MQTT-3.11.2-2 | tested |
| MQTT-3.11.3-1 | tested |
| MQTT-3.11.3-2 | tested |
| MQTT-4.7.0-1 | tested |
| MQTT-4.7.1-1 | tested |
| MQTT-4.7.1-2 | tested |
| MQTT-4.7.2-1 | n/a: Subscription matching belongs to the application. The topics tests check that the codec accepts Topic Names and Topic Filters that start with $. |
| MQTT-4.7.3-1 | tested |
| MQTT-4.7.3-2 | tested |
| MQTT-4.7.3-3 | tested |
| MQTT-4.7.3-4 | tested |
| MQTT-4.8.2-1 | tested |
| MQTT-4.8.2-2 | tested |
| MQTT-4.8.2-3 | n/a: Message delivery to Shared Subscriptions belongs to the application. |
| MQTT-4.8.2-4 | n/a: Message delivery to Shared Subscriptions belongs to the application. |
| MQTT-4.8.2-5 | n/a: Message delivery to Shared Subscriptions belongs to the application. |
| MQTT-4.8.2-6 | n/a: Message delivery to Shared Subscriptions belongs to the application. |
