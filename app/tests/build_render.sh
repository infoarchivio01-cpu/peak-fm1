#!/bin/sh
# the engine's test bench, on this computer
set -e
cd "$(dirname "$0")/../.."
mkdir -p build
${CC:-cc} -O2 -g -ffp-contract=off -std=gnu99 -Wall -Wextra $EXTRA -DPLAT_HOST -Iapp/dsp -Ifm1-base/include -o build/render app/tests/render.c app/dsp/*.c -lm
