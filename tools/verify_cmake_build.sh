#!/usr/bin/env bash
# Builds Resonant with CMake in its own tree and runs CTest. The
# development-control system builds through qmake; this check keeps the
# CMake build from breaking unnoticed (ADR-000204).
#
# The tree is a Debug configuration (assertions on, including Eigen's index
# checks) compiled with -O1: unoptimized code made the numerical solver
# tests take longer than the check is allowed to run. It is a tree of its
# own so the flags never leak into a developer's build/cmake-debug.
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
tree="${RESONANT_CMAKE_TREE:-$root/build/cmake-verify}"
generator=()
if [ ! -f "$tree/CMakeCache.txt" ] && command -v ninja >/dev/null 2>&1; then
    generator=(-G Ninja)
fi
# RESONANT_CMAKE_DEBUG_FLAGS: the Debug flags (default "-g -O1"; "-g0 -O1" builds the same code
# without debug symbols, about a fifth of the size: for a track's worktree).
# RESONANT_CMAKE_JOBS: parallel compile jobs (default: every core).
cmake -S "$root" -B "$tree" "${generator[@]}" -DCMAKE_BUILD_TYPE=Debug "-DCMAKE_CXX_FLAGS_DEBUG=${RESONANT_CMAKE_DEBUG_FLAGS:--g -O1}"
cmake --build "$tree" -j "${RESONANT_CMAKE_JOBS:-$(nproc)}"

# CTest runs with a home and XDG directories of this run's own (RES-APP-019,
# REQ-CHAT-20261129-012). Qt's test mode keeps the application tests'
# settings and data under $HOME/.qttest, one location for every run on the
# machine, so two overlapping runs (another worktree's verification, a t2's
# app group) overwrote each other's saved settings. mktemp gives every run a
# new directory, removed when the run ends. It is in the system temp
# directory, outside the source tree: the application keeps a user's files
# (scripts) under the home, and a test checks that they never land among the
# sources. The user's Python packages stay importable: PYTHONUSERBASE keeps
# pointing at them.
if [ -z "${PYTHONUSERBASE:-}" ] && command -v python3 >/dev/null 2>&1; then
    user_base="$(python3 -c 'import site; print(site.getuserbase())' 2>/dev/null || true)"
    if [ -n "$user_base" ]; then
        export PYTHONUSERBASE="$user_base"
    fi
fi
# The temp directory a caller gives (TMPDIR) can lie inside the sources - the
# test orchestrator puts each job's TMPDIR under the checkout's tmp/ when the
# path is short enough (REQ-CHAT-20261129-015) - so the profile goes to the
# system's /tmp then, and the script checks that it is outside the source tree.
inside() {  # is $1 (an existing directory) at or below $2?
    case "$(cd "$1" && pwd -P)/" in "$(cd "$2" && pwd -P)/"*) return 0 ;; esac
    return 1
}
base="${TMPDIR:-/tmp}"
if [ ! -d "$base" ] || inside "$base" "$root"; then
    base=/tmp
fi
# A Unix socket's path holds at most 107 bytes, and the tests open sockets
# deep inside their profiles: the longest is the automation server tests'
# <base>/resonant-ctest.XXXXXX/<test>/tmp/resonant-server-test-<12>/a.sock
# under the longest test name. A long TMPDIR - scripts/run_tests.py's private
# one, for example - would put it past the limit and fail those tests for a
# reason that is not theirs, so the system temp directory is used instead
# (REQ-CHAT-20261202-006).
deepest="$base/resonant-ctest.XXXXXX/resonant_app_tests_demos_0/tmp/resonant-server-test-XXXXXXXXXXXX/a.sock"
if [ "${#deepest}" -gt 107 ]; then
    echo "CTest profile: TMPDIR is too long for the tests' sockets (${#deepest} > 107 bytes); using /tmp"
    base=/tmp
fi
profile="$(mktemp -d "$base/resonant-ctest.XXXXXX")"
trap 'rm -rf "$profile"' EXIT
if inside "$profile" "$root"; then
    echo "the private CTest profile $profile is inside the source tree $root: a user's files under its home would land among the sources" >&2
    exit 1
fi
mkdir -p "$profile/home" "$profile/config" "$profile/data" "$profile/cache" "$profile/state" "$profile/runtime"
chmod 700 "$profile/runtime"
echo "CTest profile: $(basename "$profile") in the system temp directory, outside the source tree"
# What the user's own environment imports must still import in the private
# profile (numpy, protobuf: the Python tests need them); otherwise the run
# would test another environment, and it stops here with the reason.
if command -v python3 >/dev/null 2>&1; then
    for module in numpy google.protobuf; do
        if python3 -c "import $module" >/dev/null 2>&1 &&
            ! HOME="$profile/home" XDG_CONFIG_HOME="$profile/config" XDG_DATA_HOME="$profile/data" \
                XDG_CACHE_HOME="$profile/cache" python3 -c "import $module" >/dev/null 2>&1; then
            echo "the private CTest profile hides the Python module '$module' that the user's environment imports" >&2
            exit 1
        fi
    done
    echo "CTest profile: the user's Python packages import (numpy, protobuf where installed)"
    # The protobuf the profile loads can still be another release than the user's (the
    # distribution's, whenever the user's site directory is not reached). It must serve the
    # Python API, or the run stops here with the reason instead of failing in the
    # application's tests (REQ-CHAT-20261202-007).
    if HOME="$profile/home" XDG_CONFIG_HOME="$profile/config" XDG_DATA_HOME="$profile/data" \
        XDG_CACHE_HOME="$profile/cache" python3 -c "import google.protobuf" >/dev/null 2>&1; then
        protobuf="$(HOME="$profile/home" XDG_CONFIG_HOME="$profile/config" XDG_DATA_HOME="$profile/data" \
            XDG_CACHE_HOME="$profile/cache" PYTHONPATH="$root/python${PYTHONPATH:+:$PYTHONPATH}" python3 -c \
            'import google.protobuf; from resonant_api.contract import protobuf_problem; p = protobuf_problem(); print(p or "protobuf " + google.protobuf.__version__); raise SystemExit(1 if p else 0)' \
            2>&1 | tail -n 1)" || {
            echo "the private CTest profile's protobuf cannot serve the Python API: $protobuf" >&2
            exit 1
        }
        echo "CTest profile: $protobuf serves the Python API"
    fi
fi
# CTest runs its tests side by side (REQ-CHAT-20261202-006, ADR-000328): the
# core and application suites are registered as shards and sets, as the qmake
# run of scripts/run_tests.py groups them, and each test gets a profile of its
# own under this run's (tests/support/ctest_private_profile.sh), so tests
# running together never share a home or a cache. RESONANT_CTEST_JOBS: the
# tests at once (default 6). The case registered RUN_SERIAL runs alone.
export RESONANT_CTEST_PROFILE="$profile"
HOME="$profile/home" XDG_CONFIG_HOME="$profile/config" XDG_DATA_HOME="$profile/data" \
    XDG_CACHE_HOME="$profile/cache" XDG_STATE_HOME="$profile/state" XDG_RUNTIME_DIR="$profile/runtime" \
    ctest --test-dir "$tree" --output-on-failure -j "${RESONANT_CTEST_JOBS:-6}"
