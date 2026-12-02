/**
 * Runs a fuzz target without libFuzzer, for compilers that do not ship it (such as Apple clang).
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

#define SEED_COUNT FUZZ_SEED_COUNT
#define SEEDS FUZZ_SEEDS
#define MAX_SEEDS 64u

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

/* Changes the current input in one random way. The first 2 bytes of a seed configure the target. */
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
  static mqtt_byte seeds[MAX_SEEDS][MAX_INPUT];
  size_t lengths[MAX_SEEDS];
  unsigned long iterations = 200000;
  unsigned long seed = (unsigned long)time(NULL);
  unsigned long n;
  size_t i;
  int a;
  FUZZ_CHECK(SEED_COUNT <= MAX_SEEDS);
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
