#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
test_dir=$(mktemp -d)
trap 'rm -rf "$test_dir"' EXIT HUP INT TERM
for source in tests/*-test.cpp; do
  executable="$test_dir/$(basename "$source" .cpp)"
  "${CXX:-c++}" -std=c++17 -I. -O1 -g -fsanitize=address,undefined "$source" -o "$executable"
  ASAN_OPTIONS=detect_leaks=0 "$executable"
done

python3 tests/test-transition.py
python3 tests/test-association-queue.py

python3 tests/test-tx-wakeup.py

python3 tests/test-rx-batch.py
python3 tests/test-rx-release-tail.py
python3 tests/test-integration-version.py

python3 tests/test-ht-trial.py

python3 tests/test-scan-bookkeeping.py

python3 tests/test-associated-cache.py

python3 tests/test-rx-ba-reorder.py
python3 tests/test-rx-ba-lifecycle.py
python3 tests/test-rx-ccmp-padding.py

python3 tests/test-startup-profile.py

python3 tests/test-scan-survey-control.py

python3 tests/test-firmware-reorder-control.py

python3 tests/test-eapol-priority.py

python3 tests/test-airport-control-port.py

python3 tests/test-fragmented-scan.py

python3 tests/test-scan-ebs.py

python3 tests/test-link-parameters.py

python3 tests/test-ht-ldpc.py

python3 tests/test-mac-power.py

python3 tests/test-scan-regulatory.py

python3 tests/test-duplicate-hint.py

python3 tests/test-vht-negotiation.py

python3 tests/test-tahoe-be201-probe.py
python3 tests/test-tahoe-be201-wcl-observer.py

python3 tests/test-tahoe-be201-mac-guard.py

python3 tests/test-upstream-association-backport.py

python3 tests/test-tahoe-be201-mac-ready.py

python3 tests/test-deferred-keys.py
