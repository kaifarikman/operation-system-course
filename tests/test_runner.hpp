#pragma once

#include <cstdlib>
#include <exception>
#include <functional>
#include <iostream>
#include <map>
#include <stdexcept>
#include <string>

namespace bullscows::testing {

using TestCases = std::map<std::string, std::function<void()>>;

inline void require(bool condition, const std::string& expectation) {
  if (!condition) {
    throw std::runtime_error("expected: " + expectation);
  }
}

inline int runTestCase(int argc, char* argv[], const TestCases& cases) {
  const auto testCase = argc == 2 ? cases.find(argv[1]) : cases.end();
  if (testCase == cases.end()) {
    std::cerr << "unknown test case" << std::endl;
    return EXIT_FAILURE;
  }
  try {
    testCase->second();
    return EXIT_SUCCESS;
  } catch (const std::exception& error) {
    std::cerr << testCase->first << ": " << error.what() << std::endl;
    return EXIT_FAILURE;
  }
}

}
