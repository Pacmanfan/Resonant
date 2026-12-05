#!/bin/sh
# Runs one CTest test in a home, XDG directories and a TMPDIR of its own
# (REQ-CHAT-20261202-006, ADR-000328). tools/verify_cmake_build.sh runs CTest
# in parallel and names the run's private profile in RESONANT_CTEST_PROFILE;
# each test then gets <profile>/<test name>/, so tests running side by side
# never share a home (the application keeps a user's files under it) or a
# cache. Without RESONANT_CTEST_PROFILE (a developer's plain `ctest`) the
# command runs as it is.
#
# usage: ctest_private_profile.sh <test name> <command> [arguments ...]
name="$1"
shift
if [ -n "${RESONANT_CTEST_PROFILE:-}" ]; then
    dir="$RESONANT_CTEST_PROFILE/$name"
    mkdir -p "$dir/home" "$dir/config" "$dir/data" "$dir/cache" "$dir/state" "$dir/runtime" "$dir/tmp"
    chmod 700 "$dir/runtime"
    HOME="$dir/home" XDG_CONFIG_HOME="$dir/config" XDG_DATA_HOME="$dir/data" XDG_CACHE_HOME="$dir/cache" \
        XDG_STATE_HOME="$dir/state" XDG_RUNTIME_DIR="$dir/runtime" TMPDIR="$dir/tmp" exec "$@"
fi
exec "$@"
