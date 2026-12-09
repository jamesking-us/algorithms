// Everything a topic needs, plus the registry that lets the runner find topics by id.
#pragma once

#include <functional>
#include <map>
#include <string>

#include "algoviz/json.hpp"
#include "algoviz/fmath.hpp"
#include "algoviz/prng.hpp"
#include "algoviz/tracer.hpp"

namespace algoviz {

using TopicFn = std::function<void(const Json& input, Tracer& t)>;

inline std::map<std::string, TopicFn>& registry() {
  static std::map<std::string, TopicFn> topics;
  return topics;
}

struct Registrar {
  Registrar(const char* id, TopicFn run) { registry()[id] = std::move(run); }
};

}  // namespace algoviz

// Register `run` as the entry point of the topic with this id.
#define ALGOVIZ_TOPIC(id, run) const algoviz::Registrar algoviz_registrar{id, run};
