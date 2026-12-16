#!/bin/sh
# Builds the engine tests on a computer (g++) and runs the checks.
#   test/host/run.sh [file.syx ...]   checks, with these CZ files too
# The program is left as test/host/pd_test for the other commands (see pd_test.cpp).
set -e
cd "$(dirname "$0")"
g++ -std=c++17 -O2 -Wall -Wextra -o pd_test pd_test.cpp ../../src/PDEngine.cpp
./pd_test check "$@"
