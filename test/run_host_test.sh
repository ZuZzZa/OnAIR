#!/bin/sh
set -e
cd "$(dirname "$0")/.."
out="$(mktemp -d)/host_test"
c++ -std=c++17 -Wall -Wextra -fsanitize=address,undefined -Isrc test/host_test.cpp -o "$out"
"$out"
