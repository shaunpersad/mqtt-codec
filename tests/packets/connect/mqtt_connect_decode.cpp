#include "../../_catch/catch.hpp"

SCENARIO("connect decoding", "[integration][api][connect][decode]") {

  GIVEN("an mqtt 5 or 3 connect packet") {

    WHEN("it is the first interaction with the codec") {
      THEN("the codec is put in server mode") {

      }
    }
    WHEN("a previous connect packet was received") {
     THEN("Spec: The Server MUST process a second CONNECT packet sent from a Client as a Protocol Error") {

     }
    }
    WHEN("the packet has the wrong protocol name") {
      THEN("parsing is aborted with an error") {

      }
    }
    WHEN("the packet has the wrong protocol version") {
      THEN("parsing is aborted with an error") {

      }
    }
    WHEN("Spec: the Will Flag is set to 0") {
      THEN("the Will QoS MUST be set to 0 (0x00)") {

      }
      THEN("Will Retain MUST be set to 0") {

      }
    }
    WHEN("Spec: the Will Flag is set to 1") {
      THEN("the value of Will QoS can be 0 (0x00), 1 (0x01), or 2 (0x02)") {

      }
      THEN("a Will QoS value of 3 (0x03) is a Malformed Packet") {

      }
    }
    WHEN("Spec: the User Name Flag is set to 0") {
      THEN("a User Name MUST NOT be present in the Payload") {

      }
    }
    WHEN("Spec: the User Name Flag is set to 1") {
      THEN("a User Name MUST be present in the Payload") {

      }
    }
  }

  GIVEN("an mqtt 5 connect packet") {

    WHEN("the packet is valid") {

    }
    WHEN("Spec: the Will Flag is set to 1") {
      THEN("the Will Properties, Will Topic, and Will Payload fields MUST be present in the Payload") {

      }
      AND_WHEN("there are 0 will properties") {
        THEN("the callback is notified properly") {

        }
      }
      AND_WHEN("all will properties are present") {

      }
      AND_WHEN("there are invalid will properties") {

      }
    }
  }

  GIVEN("an mqtt 3 connect packet") {
    WHEN("the packet is valid") {

    }
    WHEN("Spec: the Will Flag is set to 1") {
      THEN("the Will Topic and Will Message fields MUST be present in the payload") {

      }
    }
  }
}