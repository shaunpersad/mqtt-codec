# MQTT 5.0 coverage: CONNACK

This file also lists the CONNECT statements about Response Information and Request Problem Information, because the CONNACK tests check them. The CONNACK statements about Maximum QoS, Retain Available, Maximum Packet Size, Assigned Client Identifier, and Topic Alias Maximum (MQTT-3.2.2-9 to MQTT-3.2.2-20) are in another coverage file.

| Statement | Status |
|---|---|
| MQTT-3.1.2-28 | tested |
| MQTT-3.1.2-29 | tested |
| MQTT-3.2.0-1 | tested |
| MQTT-3.2.0-2 | tested |
| MQTT-3.2.2-1 | tested |
| MQTT-3.2.2-2 | tested |
| MQTT-3.2.2-3 | n/a: The application knows whether it has Session State for the Client Identifier. |
| MQTT-3.2.2-4 | tested |
| MQTT-3.2.2-5 | n/a: Session state belongs to the application. The decoder reports Session Present. |
| MQTT-3.2.2-6 | tested |
| MQTT-3.2.2-7 | tested |
| MQTT-3.2.2-8 | tested |
| MQTT-3.2.2-21 | n/a: Keep Alive timers belong to the application. The decoder reports Server Keep Alive. |
| MQTT-3.2.2-22 | n/a: Keep Alive timers belong to the application. |
