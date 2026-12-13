// tests/unit/test_repo_root.h
//
// MC2_REPO_ROOT for the tests ported from mc2-vulkan-remastered, which read
// rule data as MC2_REPO_ROOT + "/data/defs/...". Theirs resolves the
// checkout at run time; here ctest runs mc2_tests in its build folder and
// the mc2_test_fixtures target copies data/defs there, so the root is ".".
#pragma once

#include <string>

#define MC2_REPO_ROOT (std::string("."))
