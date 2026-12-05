# WORK-000196: The Python API works with the distribution's protobuf and the newer releases

**Status:** completed
**Type:** BUG
**Request:** requests/processing/2026-12-02-the-python-api-breaks-with-the-req-chat-20261202-007.md
**Requirements:** RES-API-PY-001
**Evidence:** VER-000198, VER-000250
**Test-Suites:** core, audits
**Test-Run:** 20261203T193956-1364424, 20261203T200912-1603332, 20261204T233220-1169076

## Scope

REQ-CHAT-20261202-007 (BUG): `python/resonant_api/contract.py` built every message class with
`google.protobuf.message_factory.GetMessageClass`, which the distribution's protobuf 4.21.12
(Ubuntu's python3-protobuf 3.21.12) does not have. Where the user's site-packages are not
reached (the CMake check's private profile, `python3 -s`), that protobuf loads and every client
call fails with `AttributeError`; `EssentialChecks.EveryEssentialOperationPassesInTheBuildTree`
failed in the CMake build's CTest run on it ("MCP: exit 1"). The newer protobuf 6.33.5 in the
user's site-packages has the call, so the qmake groups passed.

The audit of every other protobuf call in `python/` found two more differences:
- `client.to_dict` passed `always_print_fields_with_no_presence`, which 4.21 does not know
  (`TypeError`); 4.21 calls the same option `including_default_value_fields`.
- `mcp.py` read `FieldDescriptor.label`, which 6.33 deprecates (a `DeprecationWarning` on every
  repeated-field check) in favour of `is_repeated`, which 4.21 does not have.
The other calls (`descriptor_pool`, `descriptor_pb2`, `ParseDict`, `MessageToDict` without the
option, `WhichOneof`, `FromString`, enum descriptors) behave alike in both releases.

## Implementation

- **`python/resonant_api/contract.py`**: `Contract.message_class` takes this protobuf's call,
  chosen on first use: `message_factory.GetMessageClass` where it exists, else
  `MessageFactory(pool).GetPrototype` (one factory for the contract's pool, so nested messages
  share their classes). `PRINT_DEFAULTS_OPTION` is `MessageToDict`'s defaults keyword as the
  running release names it. `protobuf_problem()` returns why a release cannot serve the client
  (version, location and what it lacks) or `None`; a release with neither call is refused with
  that text instead of an `AttributeError`.
- **`python/resonant_api/client.py`**: `to_dict` passes `PRINT_DEFAULTS_OPTION` (refused with
  `protobuf_problem()` when the release has neither name). Both names print the same fields:
  scalars without presence, repeated fields and maps.
- **`python/resonant_api/mcp.py`**: `_is_repeated(f)` uses `is_repeated` where it exists, else
  `label`.
- **`tools/verify_cmake_build.sh`**: the guard checked only that `google.protobuf` imports in the
  private profile. It now also asks the profile's interpreter `protobuf_problem()` and stops before
  CTest with the reason when the protobuf it loads cannot serve the Python API; otherwise it
  prints which release it is ("CTest profile: protobuf 4.21.12 serves the Python API").

## Tests

- `python/tests/test_protobuf_compatibility.py` (new, `ProtobufCompatibilityTests`, run by the
  core suite's `PythonApi.ThePackageTestsPassAgainstThisBuildsModule`): the client's paths that
  need no server - a class for each of the contract's 540 messages and its defaults as a dict,
  three requests built from keyword fields (enums by name, repeated enums, a map, a nested
  message, a Struct) and read back, the 207 MCP tools' schemas - with this interpreter's
  protobuf, and again in a child interpreter under `python3 -s`, which loads the distribution's
  protobuf when it is installed (skipped with the reason when it is not); both must give the same
  results. A protobuf without the calls (stubbed) is refused with the reason by `message_class`
  and `to_dict`.
- Reproduced without installing anything (`python3 -s` hides the user's site-packages), on the
  merged tree with the qmake debug build:
  - before the fix, `python3 -s` (protobuf 4.21.12): `message_class` AttributeError
    (GetMessageClass), `to_dict` TypeError (always_print_fields_with_no_presence); the whole
    `python/tests` suite: 33 errors, 32 of them the GetMessageClass AttributeError (the 33rd is the
    new test, which needs the new names). With the user's protobuf 6.33.5: everything passes.
  - after the fix: `python/tests`, 124 tests, OK with protobuf 4.21.12 (`PYTHONNOUSERSITE=1`)
    and with 6.33.5; the new test also passes with `-W error::DeprecationWarning` on 6.33.5.
- The wrapper's guard, run on a copy of the wrapper with the build and CTest lines replaced by
  echoes: the user's environment ("protobuf 6.33.5 serves the Python API", exit 0),
  `PYTHONNOUSERSITE=1` ("protobuf 4.21.12 serves the Python API", exit 0), a stub protobuf
  without the calls on PYTHONPATH (stops with "the private CTest profile's protobuf cannot serve
  the Python API: protobuf 3.0.0-fake (...) lacks what the Resonant Python API needs: ...", exit 1).
- The CMake check, finished by hand: `build/cmake-verify` (Debug, -g0 -O1) rebuilt on the merged
  tree, then, under a private profile made as the wrapper makes it (own HOME and XDG directories
  outside the sources) with PYTHONUSERBASE unset, so that the profile loads the distribution's
  protobuf 4.21.12:
  - `EssentialChecks.*` alone with the pre-fix package (RESONANT_PYTHON_PACKAGE_DIR): FAIL,
    "automation server: exit 1" and "MCP: exit 1", both the GetMessageClass AttributeError at
    `contract.py` line 162 - the request's failure; with the fixed package: OK (1.3 s);
  - `ctest -R resonant_app_tests`: Passed (581.5 s), EssentialChecks included.
- t2 20261203T193956-1364424 PASS (16 groups, scope all: core 4 shards with
  `PythonApi.ThePackageTestsPassAgainstThisBuildsModule`, gui 3 shards, gui-demos, scripts,
  audits, layering); `--suite core --no-cache` 20261203T200912-1603332 (the core cache ignores
  `python/tests/`).

## Regression impact and documentation

- With protobuf 6.x nothing changes: the same calls are made (GetMessageClass, the same
  MessageToDict option); `mcp.py` reads `is_repeated` instead of the deprecated `label`.
- The CMake check now stops early, with the reason, on a protobuf that lacks the calls.
- Requirement RES-API-PY-001 extended (`docs/requirements/automation_api.md`);
  `docs/reference/PYTHON_AUTOMATION.md` (which protobuf releases work, `protobuf_problem()`);
  `IMPLEMENTATION_STATUS.md` (a row for the protobuf compatibility).

## Limitations

- Tested with protobuf 4.21.12 and 6.33.5 only. The releases in between have `GetMessageClass`
  and one of the two option names, so they are expected to work; they are not installed here.
- The CMake group itself (`cmake/build_and_ctest`) can exceed its time budget before reaching
  the app tests (REQ-CHAT-20261202-006, not this request).

## Traceability

REQ-CHAT-20261202-007 -> RES-API-PY-001 -> WORK-000196 -> VER-000198

## Transitions

- 2026-12-04T00:30:16.116988+00:00 created in active by agent-dev-20261203192641-81e6ac
- 2026-12-04T01:19:21.641190+00:00 active -> completed by agent-dev-20261203192641-81e6ac
