#!/bin/sh
# Compile the real sketch against a fake Arduino core and run the timing tests on a PC.
set -e
cd "$(dirname "$0")"
g++ -std=c++17 -Wall -Wextra -O1 -I mock sim.cpp -o /tmp/nbt_sim
/tmp/nbt_sim
