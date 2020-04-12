#include "../_catch/catch.hpp"

SCENARIO("3.1 CONNECT – Connection Request", "[spec][connect]") {

  GIVEN("a Network Connection established by a Client to a Server") {

    WHEN("the first packet is sent from the Client to the Server ") {
      THEN("it MUST be a CONNECT packet [MQTT-3.1.0-1]") {

      }
      THEN("if it is not a CONNECT packet, it's a Protocol Error (assumed)") {

      }
    }
    WHEN("a second CONNECT packet is processed") {
      THEN("the Server MUST process a second CONNECT packet sent from a Client as a Protocol Error and close the Network Connection [MQTT-3.1.0-2]") {

      }
    }

    AND_GIVEN("3.1.1 CONNECT Fixed Header") {
      WHEN("a flag bit is marked as \"Reserved\"") {
        THEN("it is reserved for future use and MUST be set to the value listed [MQTT-2.1.3-1]") {

        }
      }
    }

    AND_GIVEN("3.1.2 CONNECT Variable Header") {

      AND_GIVEN("3.1.2.1 Protocol Name") {
        WHEN("a Server which supports multiple protocols uses the Protocol Name to determine whether the data is MQTT") {
          THEN("The protocol name MUST be the UTF-8 String \"MQTT\" (only supported by this codec)") {

          }
          AND_WHEN("the Server does not want to accept the CONNECT, and wishes to reveal that it is an MQTT Server") {
            THEN("it MAY send a CONNACK packet with Reason Code of 0x84 (Unsupported Protocol Version) [MQTT-3.1.2-1]") {

            }
          }
        }
      }

      AND_GIVEN("3.1.2.2 Protocol Version") {
        WHEN("a Server which supports multiple versions of the MQTT protocol uses the Protocol Version to determine which version of MQTT the Client is using") {
          THEN("the Protocol Version MUST be 5 or 4 (only supported by this codec)") {

          }
        }
        WHEN("the Server does not want to accept the CONNECT packet") {
          THEN("it MAY send a CONNACK packet with Reason Code 0x84 (Unsupported Protocol Version) [MQTT-3.1.2-2]") {

          }
        }
      }

      AND_GIVEN("3.1.2.3 Connect Flags") {
        WHEN("the Connect Flags are processed") {
          THEN("the Server MUST validate that the reserved flag in the CONNECT packet is set to 0 [MQTT-3.1.2-3]") {

          }
        }
      }

      AND_GIVEN("3.1.2.4 Clean Start") {
        WHEN("Clean Start is set to 1") {
          THEN("the Client and Server MUST discard any existing Session and start a new Session [MQTT-3.1.2-4]") {

          }
        }
        WHEN("Clean Start set to 0") {
          AND_WHEN("there is a Session associated with the Client Identifier") {
            THEN("the Server MUST resume communications with the Client based on state from the existing Session [MQTT-3.1.2-5]") {

            }
          }
          AND_WHEN("there is no Session associated with the Client Identifier") {
            THEN("the Server MUST create a new Session [MQTT-3.1.2-6]") {

            }
          }
        }
      }

      AND_GIVEN("3.1.2.5 Will Flag") {
        WHEN("the Will Flag is set to 1") {
          THEN("this indicates that a Will Message MUST be stored on the Server and associated with the Session [MQTT-3.1.2-7]") {

          }
          THEN("the Will Message MUST be published after the Network Connection is subsequently closed and either the Will Delay Interval has elapsed or the Session ends, unless the Will Message has been deleted by the Server on receipt of a DISCONNECT packet with Reason Code 0x00 (Normal disconnection) or a new Network Connection for the ClientID is opened before the Will Delay Interval has elapsed [MQTT-3.1.2-8]") {

          }
          THEN("the Will Properties, Will Topic, and Will Payload fields MUST be present in the Payload [MQTT-3.1.2-9]") {

          }
          THEN("the Will Message MUST be removed from the stored Session State in the Server once it has been published or the Server has received a DISCONNECT packet with a Reason Code of 0x00 (Normal disconnection) from the Client [MQTT-3.1.2-10]") {

          }
        }
      }

      AND_GIVEN("3.1.2.6 Will QoS") {
        WHEN("the Will Flag is set to 0") {
          THEN("the Will QoS MUST be set to 0 (0x00) [MQTT-3.1.2-11]") {

          }
        }
        WHEN("the Will Flag is set to 1") {
          THEN("the value of Will QoS can be 0 (0x00), 1 (0x01), or 2 (0x02) [MQTT-3.1.2-12]") {

          }
          THEN("a value of 3 (0x03) is a Malformed Packet") {

          }
        }
      }

      AND_GIVEN("3.1.2.7 Will Retain") {
        WHEN("the Will Flag is set to 0") {
          THEN("Will Retain MUST be set to 0 [MQTT-3.1.2-13]") {

          }
        }
        WHEN("the Will Flag is set to 1") {
          AND_WHEN("Will Retain is set to 0") {
            THEN("the Server MUST publish the Will Message as a non-retained message [MQTT-3.1.2-14]") {

            }
          }
          AND_WHEN("Will Retain is set to 1") {
            THEN("the Server MUST publish the Will Message as a retained message [MQTT-3.1.2-15]") {

            }
          }
        }
      }

      AND_GIVEN("3.1.2.8 User Name Flag") {
        WHEN("the User Name Flag is set to 0") {
          THEN("a User Name MUST NOT be present in the Payload [MQTT-3.1.2-16]") {

          }
        }
        WHEN("the User Name Flag is set to 1") {
          THEN("a User Name MUST be present in the Payload [MQTT-3.1.2-17]") {

          }
        }
      }

      AND_GIVEN("3.1.2.9 Password Flag") {
        WHEN("the Password Flag is set to 0") {
          THEN("a Password MUST NOT be present in the Payload [MQTT-3.1.2-18]") {

          }
        }
        WHEN("the Password Flag is set to 1") {
          THEN("a Password MUST be present in the Payload [MQTT-3.1.2-19]") {

          }
        }
      }

      AND_GIVEN("3.1.2.10 Keep Alive") {
        WHEN("Keep Alive is non-zero and in the absence of sending any other MQTT Control Packets") {
          THEN("the Client MUST send a PINGREQ packet [MQTT-3.1.2-20]") {

          }
        }
        WHEN("the Server returns a Server Keep Alive on the CONNACK packet") {
          THEN("the Client MUST use that value instead of the value it sent as the Keep Alive [MQTT-3.1.2-21]") {

          }
        }
        WHEN("the Keep Alive value is non-zero and the Server does not receive an MQTT Control Packet from the Client within one and a half times the Keep Alive time period") {
          THEN("it MUST close the Network Connection to the Client as if the network had failed [MQTT-3.1.2-22]") {

          }
        }
      }

      AND_GIVEN("3.1.2.11 CONNECT Properties") {
        AND_GIVEN("3.1.2.11.1 Property Length") {

        }
        AND_GIVEN("3.1.2.11.2 Session Expiry Interval") {
          WHEN("the Session Expiry Interval is greater than 0") {
            THEN("the Client and Server MUST store the Session State after the Network Connection is closed [MQTT-3.1.2-23]") {

            }
          }
        }
        AND_GIVEN("3.1.2.11.3 Receive Maximum") {

        }
        AND_GIVEN("3.1.2.11.4 Maximum Packet Size") {
          WHEN("the Server sends packets") {
            THEN("the Server MUST NOT send packets exceeding Maximum Packet Size to the Client [MQTT-3.1.2-24]") {

            }
          }
        }
      }
    }
  }
}