#!/bin/bash
# Runs every test. Needs Node.js, Python 3 and a C++ compiler; no logger required.
cd "$(dirname "$0")/.." || exit 1
fail=0
check() { if "${@:2}"; then :; else echo "FAILED: $1"; fail=1; fi; }

echo "Simulator"
for f in tests/simulator/*.js; do check "$f" node "$f"; done

echo "Firmware"
# Each script pulls real code out of main.cpp into a small program for this computer.
build="$(mktemp -d)"
cp tests/firmware/host*.py "$build/"
for n in host host2 host3 host4 host5 host6; do
  check "$n" bash -c 'python3 "$1/$2.py" "$1" && c++ -std=c++17 -fsanitize=address,undefined -o "$1/$2" "$1/$2.cpp" && "$1/$2"' _ "$build" "$n"
done

if [ $fail = 0 ]; then echo "All tests passed"; else echo "Some tests failed"; fi
exit $fail
