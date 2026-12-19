// Everything a topic needs, and the macro that registers it with the runner.
//
// A topic is one file, impl/c/topics/<module>/<topic>.c, that ends with
//
//     static void run(const AvJson *input, AvTracer *t) { ... }
//
//     ALGOVIZ_TOPIC("sorting/quicksort", run);
//
// The build finds every file under topics/ and gives each its own ALGOVIZ_TOPIC_SYMBOL, so adding a
// topic never means editing a shared list.
#ifndef ALGOVIZ_TOPIC_H
#define ALGOVIZ_TOPIC_H

#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "algoviz/fmath.h"
#include "algoviz/json.h"
#include "algoviz/memory.h"
#include "algoviz/prng.h"
#include "algoviz/tracer.h"

typedef void (*AvTopicFn)(const AvJson *input, AvTracer *t);

typedef struct {
  const char *id;
  AvTopicFn run;
} AvTopic;

// Register `run` as the entry point of the topic with this id. CMake defines ALGOVIZ_TOPIC_SYMBOL
// for each topic file (algoviz_topic_<module>__<topic>) and lists them all in a generated table.
#define ALGOVIZ_TOPIC(id, run)                    \
  extern const AvTopic ALGOVIZ_TOPIC_SYMBOL;      \
  const AvTopic ALGOVIZ_TOPIC_SYMBOL = {id, run}

#endif
