#ifndef MQTT_CODEC_FUZZ_SUPPORT_H
#define MQTT_CODEC_FUZZ_SUPPORT_H

#include "mqtt_codec/mqtt_codec.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

/* Aborts with the failed condition, so that libFuzzer and the standalone driver both report a crash. */
#define FUZZ_CHECK(condition)                                                                                          \
  do {                                                                                                                 \
    if (!(condition)) {                                                                                                \
      fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #condition);                                    \
      abort();                                                                                                         \
    }                                                                                                                  \
  } while (0)

/* The number of connection states that fuzz_prepare can set up. */
#define FUZZ_SCENARIOS 8u

/**
 * Initializes the codec, then moves it to the connection state that `scenario` names:
 * 0. A new server.
 * 1. A v5 server after a CONNECT with the Authentication Method "SCRAM".
 * 2. A connected v5 server. It announced a Receive Maximum of 3 and a Topic Alias Maximum of 5.
 * 3. A connected v3.1.1 server.
 * 4. A v5 client after its CONNECT. It announced a Receive Maximum of 3 and a Topic Alias Maximum of 5.
 * 5. A v3.1.1 client after its CONNECT.
 * 6. A connected v5 client.
 * 7. A connected v3.1.1 client.
 * The setup runs the callbacks in `settings`, with `context` as the codec context.
 */
void fuzz_prepare(mqtt_codec *codec, mqtt_codec_settings *settings, void *context, unsigned scenario);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

/* Each target defines the seeds that the standalone driver mutates, as hex strings. */
extern const char *const FUZZ_SEEDS[];
extern const size_t FUZZ_SEED_COUNT;

#endif
