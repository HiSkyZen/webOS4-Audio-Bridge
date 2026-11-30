#!/bin/sh
# Offline controller tests (no TV). With --tv also the ARM bridge tests on the
# TV over SSH (public key; see scripts/tv.py), which build the test helpers first.
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
sh "$ROOT/tests/test_controller.sh"
if [ "${1:-}" = --tv ]; then
    sh "$ROOT/scripts/build.sh" --tests
    python3 -u "$ROOT/tests/test_tv_mock.py"
fi
