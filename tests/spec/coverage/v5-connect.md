# MQTT 5.0 coverage: CONNECT

The CONNECT statements that other files own are in `v5-connack.md` (Response Information and Request Problem Information), `v5-publish.md` (Maximum Packet Size and Topic Alias Maximum), and `v5-auth.md` (rejected CONNECT).

| Statement | Status |
|---|---|
| MQTT-3.1.0-1 | tested |
| MQTT-3.1.0-2 | tested |
| MQTT-3.1.2-1 | tested |
| MQTT-3.1.2-2 | tested |
| MQTT-3.1.2-3 | tested |
| MQTT-3.1.2-4 | n/a: Session state belongs to the application. The decoder reports Clean Start. |
| MQTT-3.1.2-5 | n/a: Session state belongs to the application. |
| MQTT-3.1.2-6 | n/a: Session state belongs to the application. |
| MQTT-3.1.2-7 | n/a: Will storage belongs to the application. |
| MQTT-3.1.2-8 | n/a: Will publication belongs to the application. |
| MQTT-3.1.2-9 | tested |
| MQTT-3.1.2-10 | n/a: Will storage belongs to the application. |
| MQTT-3.1.2-11 | tested |
| MQTT-3.1.2-12 | tested |
| MQTT-3.1.2-13 | tested |
| MQTT-3.1.2-14 | n/a: Will publication belongs to the application. |
| MQTT-3.1.2-15 | n/a: Will publication belongs to the application. |
| MQTT-3.1.2-16 | tested |
| MQTT-3.1.2-17 | tested |
| MQTT-3.1.2-18 | tested |
| MQTT-3.1.2-19 | tested |
| MQTT-3.1.2-20 | n/a: Keep Alive timers belong to the application. |
| MQTT-3.1.2-21 | n/a: Keep Alive timers belong to the application. The decoder reports Server Keep Alive. |
| MQTT-3.1.2-22 | n/a: Keep Alive timers belong to the application. |
| MQTT-3.1.2-23 | n/a: Session state belongs to the application. |
| MQTT-3.1.2-30 | tested |
| MQTT-3.1.3-1 | tested |
| MQTT-3.1.3-2 | n/a: The application uses the Client Identifier to find session state. |
| MQTT-3.1.3-3 | tested |
| MQTT-3.1.3-4 | tested |
| MQTT-3.1.3-5 | tested |
| MQTT-3.1.3-6 | n/a: The application assigns a unique Client Identifier. The codec checks that a successful CONNACK carries one (MQTT-3.2.2-16). |
| MQTT-3.1.3-7 | n/a: The application assigns a Client Identifier and sends it in the CONNACK. |
| MQTT-3.1.3-8 | n/a: The application decides which Client Identifiers to reject. |
| MQTT-3.1.3-9 | n/a: Will publication belongs to the application. |
| MQTT-3.1.3-10 | n/a: Will publication belongs to the application. The decoder reports User Properties in order. |
| MQTT-3.1.3-11 | tested |
| MQTT-3.1.3-12 | tested |
| MQTT-3.1.4-1 | tested |
| MQTT-3.1.4-2 | tested |
| MQTT-3.1.4-3 | n/a: Session takeover belongs to the application. |
| MQTT-3.1.4-4 | n/a: Session state belongs to the application. |
| MQTT-3.1.4-5 | n/a: The application decides to accept a connection and encodes the CONNACK. |
