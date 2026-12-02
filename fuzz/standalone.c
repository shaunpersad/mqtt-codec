/**
 * Runs LLVMFuzzerTestOneInput without libFuzzer, for compilers that do not ship it (such as Apple clang).
 *
 * Usage:
 *   mqtt_codec_fuzz [--iterations N] [--seed S]  Mutates the built-in seeds N times. The default is 200,000.
 *   mqtt_codec_fuzz FILE...                       Runs each file once, such as a saved crash input.
 *   mqtt_codec_fuzz --write-corpus DIR            Writes the built-in seeds to DIR, as a corpus for libFuzzer.
 *
 * When a check fails, the driver writes the input to "fuzz-crash.bin" in the current directory.
 */

#include "fuzz_support.h"

#include <fcntl.h>
#include <signal.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#define MAX_INPUT 4096u

/*
 * Each seed is one config byte, one split byte, then packets. The low 3 bits of the config byte pick the scenario
 * that fuzz_prepare describes.
 */
static const char *const SEEDS[] = {
  /* New server: a v5 CONNECT with a Will, properties, User Name, and Password. */
  "00 03 10 2f 00 04 4d 51 54 54 05 ce 00 3c 0a 11 00 00 00 0a 21 00 0a 17 01 00 01 63 07 01 01 02 00 00 00 05 "
  "00 01 77 00 03 61 62 63 00 01 75 00 02 70 77",
  /* New server: a v3.1.1 CONNECT with a Will, then a PINGREQ. */
  "00 05 10 1c 00 04 4d 51 54 54 04 ee 00 3c 00 01 63 00 03 61 2f 62 00 02 68 69 00 01 75 00 01 70 c0 00",
  /* New server: a CONNECT with a bad protocol level. */
  "00 01 10 0d 00 04 4d 51 54 54 03 02 00 3c 00 01 63",
  /* v5 server during enhanced authentication: AUTH 0x18 with the method. */
  "01 02 f0 0a 18 08 15 00 05 53 43 52 41 4d",
  /* Connected v5 server: PUBLISH QoS 1 with a Topic Alias, PUBREL, SUBSCRIBE, UNSUBSCRIBE, PINGREQ, DISCONNECT. */
  "02 04 32 0a 00 01 74 00 01 03 23 00 01 78 62 02 00 01 82 09 00 01 00 00 03 61 2f 23 01 a2 06 00 01 00 00 01 61 "
  "c0 00 e0 00",
  /* Connected v5 server: a Shared Subscription, a QoS 2 PUBLISH with a Payload Format Indicator, a DISCONNECT 0x04. */
  "02 07 82 12 00 02 00 00 0c 24 73 68 61 72 65 2f 67 2f 61 2f 2b 02 34 0b 00 01 61 00 02 02 01 01 68 69 21 "
  "e0 02 04 00",
  /* Connected v3.1.1 server. */
  "03 03 30 04 00 01 74 78 82 06 00 01 00 01 61 00 a2 05 00 01 00 01 61 c0 00 e0 00",
  /* v5 client after CONNECT: a CONNACK with properties. */
  "04 02 20 0b 00 00 08 21 00 0a 22 00 05 24 01",
  /* v5 client after CONNECT: a refusing CONNACK. */
  "04 01 20 03 00 87 00",
  /* v3.1.1 client after CONNECT. */
  "05 01 20 02 01 00",
  /* Connected v5 client: SUBACK, UNSUBACK, PUBLISH, PUBACK, PINGRESP, DISCONNECT from the server. */
  "06 05 90 05 00 01 00 00 01 b0 04 00 01 00 00 30 05 00 01 74 00 78 40 02 00 01 d0 00 e0 02 8b 00",
  /* Connected v3.1.1 client. */
  "07 02 90 03 00 01 00 b0 02 00 01 30 04 00 01 74 78 d0 00",
};

#define SEED_COUNT (sizeof(SEEDS) / sizeof(SEEDS[0]))

static mqtt_byte current[MAX_INPUT];
static size_t current_length;

static void save_crash(int signal_number) {
  int fd = open("fuzz-crash.bin", O_WRONLY | O_CREAT | O_TRUNC, 0644);
  if (fd >= 0) {
    ssize_t written = write(fd, current, current_length);
    (void)written;
    close(fd);
  }
  signal(signal_number, SIG_DFL);
  raise(signal_number);
}

static size_t parse_hex(const char *text, mqtt_byte *out) {
  size_t length = 0;
  while (*text) {
    unsigned value;
    if (*text == ' ') {
      text++;
      continue;
    }
    FUZZ_CHECK(sscanf(text, "%2x", &value) == 1);
    out[length++] = (mqtt_byte)value;
    text += 2;
  }
  return length;
}

static uint64_t rng_state;

static uint32_t next_random(void) {
  rng_state ^= rng_state << 13u;
  rng_state ^= rng_state >> 7u;
  rng_state ^= rng_state << 17u;
  return (uint32_t)(rng_state >> 32u);
}

static void insert_bytes(const mqtt_byte *bytes, size_t count, size_t at) {
  if (current_length + count > MAX_INPUT) {
    return;
  }
  memmove(current + at + count, current + at, current_length - at);
  memcpy(current + at, bytes, count);
  current_length += count;
}

/* Changes the current input in one random way. */
static void mutate(const mqtt_byte seeds[][MAX_INPUT], const size_t *lengths) {
  static const mqtt_byte interesting[] = { 0x00, 0x01, 0x02, 0x7f, 0x80, 0xff, 0xfe, 0x3f, 0x40, 0xc0 };
  size_t at = current_length ? next_random() % current_length : 0;
  switch (next_random() % 8u) {
    case 0:
      if (current_length) {
        current[at] ^= (mqtt_byte)(1u << (next_random() % 8u));
      }
      break;
    case 1:
      if (current_length) {
        current[at] = interesting[next_random() % sizeof(interesting)];
      }
      break;
    case 2:
      if (current_length) {
        current[at] = (mqtt_byte)next_random();
      }
      break;
    case 3: {
      mqtt_byte byte = (mqtt_byte)next_random();
      insert_bytes(&byte, 1, at);
      break;
    }
    case 4:
      if (current_length > 2 && at >= 2) {
        size_t count = 1 + next_random() % 4u;
        if (at + count > current_length) {
          count = current_length - at;
        }
        memmove(current + at, current + at + count, current_length - at - count);
        current_length -= count;
      }
      break;
    case 5:
      if (current_length > 2) {
        current_length = 2 + next_random() % (current_length - 1);
      }
      break;
    case 6: {
      /* Appends the packets of another seed. */
      size_t other = next_random() % SEED_COUNT;
      if (lengths[other] > 2) {
        insert_bytes(seeds[other] + 2, lengths[other] - 2, current_length);
      }
      break;
    }
    default:
      if (current_length) {
        current[next_random() % 2u] = (mqtt_byte)next_random();
      }
      break;
  }
}

static int run_files(int argc, char **argv) {
  int i;
  for (i = 1; i < argc; i++) {
    FILE *file = fopen(argv[i], "rb");
    if (!file) {
      fprintf(stderr, "cannot open %s\n", argv[i]);
      return 1;
    }
    current_length = fread(current, 1, MAX_INPUT, file);
    fclose(file);
    LLVMFuzzerTestOneInput(current, current_length);
    printf("%s: ok\n", argv[i]);
  }
  return 0;
}

static int write_corpus(const char *directory, const mqtt_byte seeds[][MAX_INPUT], const size_t *lengths) {
  size_t i;
  for (i = 0; i < SEED_COUNT; i++) {
    char path[1024];
    FILE *file;
    snprintf(path, sizeof(path), "%s/seed-%02u.bin", directory, (unsigned)i);
    file = fopen(path, "wb");
    if (!file) {
      fprintf(stderr, "cannot write %s\n", path);
      return 1;
    }
    fwrite(seeds[i], 1, lengths[i], file);
    fclose(file);
  }
  return 0;
}

int main(int argc, char **argv) {
  static mqtt_byte seeds[SEED_COUNT][MAX_INPUT];
  size_t lengths[SEED_COUNT];
  unsigned long iterations = 200000;
  unsigned long seed = (unsigned long)time(NULL);
  unsigned long n;
  size_t i;
  int a;
  for (i = 0; i < SEED_COUNT; i++) {
    lengths[i] = parse_hex(SEEDS[i], seeds[i]);
  }
  if (argc == 3 && strcmp(argv[1], "--write-corpus") == 0) {
    return write_corpus(argv[2], seeds, lengths);
  }
  if (argc > 1 && strncmp(argv[1], "--", 2) != 0) {
    return run_files(argc, argv);
  }
  for (a = 1; a + 1 < argc; a += 2) {
    if (strcmp(argv[a], "--iterations") == 0) {
      iterations = strtoul(argv[a + 1], NULL, 10);
    } else if (strcmp(argv[a], "--seed") == 0) {
      seed = strtoul(argv[a + 1], NULL, 10);
    }
  }
  printf("seed %lu, %lu iterations\n", seed, iterations);
  fflush(stdout);
  rng_state = seed * 0x9E3779B97F4A7C15u + 1u;
  signal(SIGABRT, save_crash);
  signal(SIGSEGV, save_crash);
  for (i = 0; i < SEED_COUNT; i++) {
    memcpy(current, seeds[i], lengths[i]);
    current_length = lengths[i];
    LLVMFuzzerTestOneInput(current, current_length);
  }
  for (n = 0; n < iterations; n++) {
    size_t pick = next_random() % SEED_COUNT;
    unsigned mutations = 1 + next_random() % 6u;
    memcpy(current, seeds[pick], lengths[pick]);
    current_length = lengths[pick];
    while (mutations--) {
      mutate((const mqtt_byte(*)[MAX_INPUT])seeds, lengths);
    }
    LLVMFuzzerTestOneInput(current, current_length);
  }
  printf("ok\n");
  return 0;
}
