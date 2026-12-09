// Run topics and write their traces.
//
// Usage: algoviz-runner <manifest>
// Each manifest line is: topic-id <TAB> input-name <TAB> input-path <TAB> output-path
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

int main(int argc, char** argv) {
  if (argc != 2) {
    std::cerr << "usage: algoviz-runner <manifest>\n";
    return 2;
  }
  std::ifstream manifest(argv[1]);
  std::string line;
  while (std::getline(manifest, line)) {
    if (line.empty()) continue;
    std::vector<std::string> parts;
    std::istringstream fields(line);
    for (std::string part; std::getline(fields, part, '\t');) parts.push_back(part);
    const std::string& topic = parts.at(0);

    auto found = algoviz::registry().find(topic);
    if (found == algoviz::registry().end()) {
      std::cerr << "unknown topic: " << topic << '\n';
      return 1;
    }
    std::ifstream in(parts.at(2));
    std::stringstream text;
    text << in.rdbuf();
    try {
      algoviz::Json input = algoviz::Json::parse(text.str());
      std::ofstream out(parts.at(3));
      algoviz::Tracer tracer(&out);
      tracer.header(topic, parts.at(1));
      found->second(input, tracer);
    } catch (const std::exception& error) {
      std::cerr << topic << " " << parts.at(1) << ": " << error.what() << '\n';
      return 1;
    }
  }
  return 0;
}
