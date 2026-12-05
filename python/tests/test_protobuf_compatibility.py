"""The Python API on every protobuf the build accepts (REQ-CHAT-20261202-007, RES-API-PY-001).

The distribution's protobuf (4.21, Ubuntu's python3-protobuf) has no
message_factory.GetMessageClass and calls MessageToDict's defaults option
including_default_value_fields; the newer releases (6.x, from pip) have no
MessageFactory.GetPrototype and call it always_print_fields_with_no_presence.
The client's paths that need no server - a class for every message of the
contract, every message's defaults as a dict, requests built from keyword
fields and read back, the MCP tools' schemas - run with this interpreter's
protobuf and again in a child interpreter with the user's site-packages off
(python3 -s), which loads the distribution's protobuf when it is installed:
the one the CMake check's private profile loads. Both give the same results.
Uses the build's descriptor set (RESONANT_API_DESCRIPTORS) or protoc.

    python3 -s python/tests/test_protobuf_compatibility.py --exercise   # the child's part, as JSON
"""

import json
import os
import pathlib
import shutil
import subprocess
import sys
import types
import unittest
from unittest import mock

ROOT = pathlib.Path(__file__).resolve().parents[2]
DESCRIPTORS = os.environ.get("RESONANT_API_DESCRIPTORS", "")
HAVE_CONTRACT = bool(DESCRIPTORS and os.path.isfile(DESCRIPTORS)) or bool(shutil.which("protoc"))

try:
    import google.protobuf  # noqa: F401

    HAVE_PROTOBUF = True
except ImportError:  # pragma: no cover
    HAVE_PROTOBUF = False

# Requests built from keyword fields as a script writes them: enums by name, repeated
# enums, a map, a nested message, a google.protobuf.Struct with a list inside.
REQUESTS = {
    "SessionService.OpenSession": {"client_name": "compatibility", "source_interface": "SOURCE_INTERFACE_PYTHON",
                                   "requested_permissions": ["PERMISSION_READ", "PERMISSION_MODIFY"]},
    "GeometryService.CreatePrimitive": {"kind_id": "box", "parameters": {"width": 0.1, "height": 0.02},
                                        "local_transform": {"position_meters": {"x_meters": 0.5}}},
    "MultiphysicsService.SetPhysicalSystem": {"definition": {"id": "sys-1", "stages": [{"kind": "piezo", "gain": 2.5}]}},
}


def exercise() -> dict:
    """What the client makes of the contract with the protobuf this interpreter loads."""
    import google.protobuf
    from google.protobuf import message_factory

    from resonant_api.client import Client, to_dict
    from resonant_api.contract import PRINT_DEFAULTS_OPTION, load_contract, protobuf_problem
    from resonant_api.mcp import LEVELS, McpAdapter

    contract = load_contract()
    defaults = {name: to_dict(contract.message_class(name)()) for name in sorted(contract.messages)}
    client = Client(None, contract=contract, open_session=False)
    requests = {}
    for method, fields in REQUESTS.items():
        request = client.request(method, header={"session_id": "s-1", "request_id": "r-1"}, **fields)
        again = contract.message_class(contract.method(method).input_type).FromString(request.SerializeToString())
        if again != request:
            raise AssertionError(f"{method}: the request read back differs from the one written")
        requests[method] = to_dict(again)
    return {
        "protobuf": {
            "version": google.protobuf.__version__,
            "message_class": "GetMessageClass" if hasattr(message_factory, "GetMessageClass") else "MessageFactory.GetPrototype",
            "defaults_option": PRINT_DEFAULTS_OPTION,
            "problem": protobuf_problem(),
        },
        "defaults": defaults,
        "requests": requests,
        "tools": McpAdapter(client, allow=LEVELS).tools(),
    }


@unittest.skipUnless(HAVE_PROTOBUF, "protobuf is not installed")
@unittest.skipUnless(HAVE_CONTRACT, "neither the build's descriptor set nor protoc is available")
class ProtobufCompatibilityTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.ours = exercise()

    def test_the_client_works_with_this_interpreters_protobuf(self):
        ours = self.ours
        self.assertIsNone(ours["protobuf"]["problem"])
        self.assertGreater(len(ours["defaults"]), 100)
        # Fields at their defaults are printed (scalars, repeated fields, maps); messages are not.
        self.assertEqual(ours["defaults"]["resonant.v1.RequestHeader"], {"session_id": "", "request_id": "", "idempotency_key": "", "dry_run": False})
        self.assertEqual(ours["defaults"]["resonant.v1.CreatePrimitiveRequest"],
                         {"kind_id": "", "name": "", "parameters": {}, "parent_id": "", "material_id": ""})
        opened = ours["requests"]["SessionService.OpenSession"]
        self.assertEqual(opened["header"]["session_id"], "s-1")
        self.assertEqual(opened["source_interface"], "SOURCE_INTERFACE_PYTHON")
        self.assertEqual(opened["requested_permissions"], ["PERMISSION_READ", "PERMISSION_MODIFY"])
        created = ours["requests"]["GeometryService.CreatePrimitive"]
        self.assertEqual(created["parameters"], {"width": 0.1, "height": 0.02})
        self.assertEqual(created["local_transform"]["position_meters"]["x_meters"], 0.5)
        system = ours["requests"]["MultiphysicsService.SetPhysicalSystem"]["definition"]
        self.assertEqual(system, {"id": "sys-1", "stages": [{"kind": "piezo", "gain": 2.5}]})
        self.assertTrue(any(t["name"] == "set_programmable_structure" for t in ours["tools"]))

    def test_the_client_works_with_the_distributions_protobuf(self):
        """python3 -s: the user's site-packages off, as in the CMake check's private profile."""
        probe = subprocess.run([sys.executable, "-s", "-c", "import google.protobuf; print(google.protobuf.__version__)"],
                               capture_output=True, text=True, timeout=60)
        if probe.returncode != 0:
            self.skipTest("python3 -s imports no protobuf: the distribution's protobuf is not installed")
        env = dict(os.environ)
        env["PYTHONPATH"] = os.pathsep.join(p for p in (str(ROOT / "python"), env.get("PYTHONPATH", "")) if p)
        child = subprocess.run([sys.executable, "-s", str(pathlib.Path(__file__).resolve()), "--exercise"],
                               capture_output=True, text=True, env=env, timeout=300)
        self.assertEqual(child.returncode, 0, f"protobuf {probe.stdout.strip()} under python3 -s:\n{child.stderr[-4000:]}")
        theirs = json.loads(child.stdout)
        ours = self.ours
        self.assertEqual(theirs["protobuf"]["version"], probe.stdout.strip())
        self.assertIsNone(theirs["protobuf"]["problem"])
        routes = f"protobuf {theirs['protobuf']} under python3 -s against {ours['protobuf']} here"
        for part in ("defaults", "requests", "tools"):
            self.assertEqual(theirs[part], ours[part], f"{part} differ: {routes}")

    def test_a_protobuf_without_the_calls_it_needs_is_refused_with_the_reason(self):
        from resonant_api import client, contract

        bare_factory = types.SimpleNamespace(MessageFactory=type("MessageFactory", (), {"__init__": lambda self, pool=None: None}))
        bare_json = types.SimpleNamespace(MessageToDict=lambda message, preserving_proto_field_name=False: {})
        fresh = contract.Contract(contract.find_descriptor_set())
        header = contract.load_contract().message_class("resonant.v1.RequestHeader")()  # a class made before
        with mock.patch.object(contract, "message_factory", bare_factory), mock.patch.object(contract, "json_format", bare_json), \
                mock.patch.object(client, "PRINT_DEFAULTS_OPTION", None):
            problem = contract.protobuf_problem()
            self.assertIsNotNone(problem)
            self.assertIn(f"protobuf {google.protobuf.__version__} (", problem)
            self.assertIn("GetMessageClass or MessageFactory.GetPrototype", problem)
            self.assertIn("always_print_fields_with_no_presence or including_default_value_fields", problem)
            with self.assertRaises(RuntimeError) as refused:
                fresh.message_class("resonant.v1.RequestHeader")
            self.assertEqual(str(refused.exception), problem)
            with self.assertRaises(RuntimeError) as refused:
                client.to_dict(header)
            self.assertEqual(str(refused.exception), problem)


if __name__ == "__main__":
    if sys.argv[1:] == ["--exercise"]:
        print(json.dumps(exercise()))
    else:
        unittest.main()
