#!/bin/sh
# Builds the macOS port from scratch settings and runs its tests. Run this on
# a Mac before installing a build, after rebasing onto a new upstream release,
# and after Homebrew moves Qt to a new version.
#
# usage: ci/macos-gate.sh [build directory]
set -eu

cd "$(dirname "$0")/.."
build=${1:-build-gate}
log=$build/gate.log

[ "$(uname -s)" = Darwin ] || { echo "macos-gate: this checks the macOS build, run it on a Mac" >&2; exit 2; }
command -v brew >/dev/null || { echo "macos-gate: Homebrew is needed for Qt and the other dependencies" >&2; exit 2; }

mkdir -p "$build"
echo "Qt $(brew list --versions qt | awk '{print $2}'), $(sw_vers -productName) $(sw_vers -productVersion), $(git describe --always --dirty)"

cmake -GNinja -S . -B "$build" \
    -DCMAKE_BUILD_TYPE=RelWithDebInfo \
    -DCMAKE_PREFIX_PATH="$(brew --prefix)" \
    -DBUILD_TESTING=ON \
    -DDISTRIBUTOR="gate" >"$log" 2>&1 || { tail -30 "$log"; echo "macos-gate: configure failed" >&2; exit 1; }

cmake --build "$build" >>"$log" 2>&1 || { grep -B2 -A12 "error:" "$log" | head -60; echo "macos-gate: build failed" >&2; exit 1; }

# Warnings in the port's own sources are treated as failures; upstream's are only counted.
ours=$(grep -c "src/macos/.*warning:" "$log" || true)
theirs=$(grep "warning:" "$log" | grep -vc "src/macos/" || true)
echo "warnings: $ours in src/macos, $theirs elsewhere"

# Headless, so the tests do not put windows on the screen of whoever is using the Mac.
QT_QPA_PLATFORM=offscreen ctest --test-dir "$build" --output-on-failure >>"$log" 2>&1 || { tail -40 "$log"; echo "macos-gate: tests failed" >&2; exit 1; }
grep -E "tests passed|tests failed" "$log" | tail -1

"$build/src/Quickshell.app/Contents/MacOS/Quickshell" --version >/dev/null || { echo "macos-gate: the built binary does not start" >&2; exit 1; }

[ "$ours" -eq 0 ] || { grep "src/macos/.*warning:" "$log" | head -10; echo "macos-gate: warnings in src/macos" >&2; exit 1; }
echo "gate passed"
