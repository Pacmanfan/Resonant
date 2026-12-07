"""The automation API from the outside (REQ-CHAT-20261126-012, REQ-CHAT-20261128-003).

Against a real headless host (resonant-automation) and its built-in automation
server. Clients use the server's Unix-domain socket and its loopback TCP port.
Covered: structured errors, the session Hello and its refusals, discovery of
the running server and of what it offers, sessions and permissions, optimistic
concurrency between clients, idempotent retries, transactions, events with
snapshots and resumption, streams closed early, jobs and streamed results, the
MCP adapter's tools and permission levels, the command line on the same
contract, the in-process transport, and call latencies. The gRPC bridge, an
optional gateway in front of the server, is checked when grpcio is installed.
Skipped when this build has no automation API (RESONANT_AUTOMATION_HOST /
RESONANT_API_DESCRIPTORS unset or missing).
"""

import json
import os
import pathlib
import shutil
import statistics
import subprocess
import tempfile
import threading
import time
import unittest

HOST = os.environ.get("RESONANT_AUTOMATION_HOST", "")
DESCRIPTORS = os.environ.get("RESONANT_API_DESCRIPTORS", "")
AVAILABLE = bool(HOST and DESCRIPTORS and os.path.isfile(HOST) and os.path.isfile(DESCRIPTORS))

try:
    import grpc  # noqa: F401

    HAVE_GRPC = True
except ImportError:  # pragma: no cover
    HAVE_GRPC = False


def _start_host(directory: pathlib.Path, *extra):
    socket_path = directory / "automation.sock"
    process = subprocess.Popen([HOST, "--socket", str(socket_path), "--tcp", "127.0.0.1:0", "--discovery-dir", str(directory / "servers"), *extra],
                               stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
    line = process.stdout.readline()
    if not line:
        raise RuntimeError("the host did not start: " + process.stderr.read())
    info = json.loads(line)
    return process, info, pathlib.Path(info["tokenFile"]).read_text().strip()


# The application's socket inside its runtime directory, and the longest path a Unix socket address holds
# (sun_path is 108 bytes on Linux, one of them the terminating NUL).
_APP_SOCKET = pathlib.Path("resonant") / "automation.sock"
_SUN_PATH_MAX = 107


def _runtime_dir_whose_socket_fits() -> pathlib.Path:
    """A fresh XDG_RUNTIME_DIR for the desktop application whose socket path fits sun_path: under the
    test's TMPDIR when it fits, else a short directory under /tmp, as scripts/run_tests.py falls back
    for its own scratch. A checkout whose path just meets the runner's budget gave an 86-character
    runtime directory, the application refused to start ("the socket path is too long") and the test
    failed without saying why (REQ-AUTO-20261202-002)."""
    runtime = pathlib.Path(tempfile.mkdtemp(prefix="resonant-runtime-"))
    if len(os.fsencode(runtime / _APP_SOCKET)) <= _SUN_PATH_MAX:
        return runtime
    shutil.rmtree(runtime, ignore_errors=True)
    return pathlib.Path(tempfile.mkdtemp(prefix="rrt-", dir="/tmp"))


class DesktopRuntimeDirectory(unittest.TestCase):
    """The runtime directory the desktop test gives the application (REQ-AUTO-20261202-002)."""

    def test_a_runtime_directory_under_a_long_tmpdir_falls_back_to_one_whose_socket_fits(self):
        base = pathlib.Path(tempfile.mkdtemp(prefix="resonant-long-"))
        long_dir = base / ("d" * (100 - len(str(base))))
        long_dir.mkdir()
        saved = tempfile.tempdir
        try:
            tempfile.tempdir = str(long_dir)
            runtime = _runtime_dir_whose_socket_fits()
            try:
                self.assertLessEqual(len(os.fsencode(runtime / _APP_SOCKET)), _SUN_PATH_MAX)
                self.assertFalse(str(runtime).startswith(str(long_dir)))
                self.assertEqual(list(long_dir.iterdir()), [], "the directory that did not fit was left behind")
            finally:
                shutil.rmtree(runtime, ignore_errors=True)
        finally:
            tempfile.tempdir = saved
            shutil.rmtree(base, ignore_errors=True)

    def test_a_runtime_directory_under_a_short_tmpdir_is_kept_there(self):
        base = pathlib.Path(tempfile.mkdtemp(prefix="rs-", dir="/tmp"))
        saved = tempfile.tempdir
        try:
            tempfile.tempdir = str(base)
            runtime = _runtime_dir_whose_socket_fits()
            self.assertEqual(runtime.parent, base)
        finally:
            tempfile.tempdir = saved
            shutil.rmtree(base, ignore_errors=True)


def resonant_methods(contract):
    """The resonant.v1 methods Resonant serves: all but LumaForgeService, which the LumaForge program
    serves (REQ-CHAT-20261206-020)."""
    return {name for name in contract.methods if name.startswith("/resonant.v1.") and not name.startswith("/resonant.v1.LumaForgeService/")}


@unittest.skipUnless(AVAILABLE, "this build has no automation API (protobuf) or the host was not given")
class AutomationApiTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        from resonant_api import load_contract

        cls.contract = load_contract()
        cls.dir = pathlib.Path(tempfile.mkdtemp(prefix="resonant-api-"))
        (cls.dir / "projects").mkdir()
        cls.host, cls.info, cls.token = _start_host(cls.dir, "--project-dir", str(cls.dir / "projects"), "--allow-files")
        cls.socket, cls.tcp = cls.info["socket"], cls.info["tcp"]
        cls.server = None
        if HAVE_GRPC:
            from resonant_api.bridge import serve

            cls.server, port = serve(cls.socket, cls.token, port=0, contract=cls.contract)
            cls.target = f"127.0.0.1:{port}"

    @classmethod
    def tearDownClass(cls):
        if cls.server is not None:
            cls.server.stop(0).wait()
            cls.server.bridge.local.close()
        cls.host.terminate()
        cls.host.wait(10)
        cls.host.stdout.close()
        cls.host.stderr.close()
        shutil.rmtree(cls.dir, ignore_errors=True)

    def client(self, name="test", over="local", **kw):
        """A client over the server's socket ("local"), its loopback TCP port ("tcp"), or the gRPC gateway ("grpc")."""
        from resonant_api import connect

        if over == "grpc":
            if not HAVE_GRPC:
                self.skipTest("grpcio is not installed (the gRPC gateway is optional)")
            return connect(grpc_target=self.target, token=self.token, client_name=name, contract=self.contract, **kw)
        if over == "tcp":
            return connect(tcp=self.tcp, token=self.token, client_name=name, contract=self.contract, **kw)
        return connect(socket_path=self.socket, token=self.token, client_name=name, contract=self.contract, **kw)

    # --- basics ---------------------------------------------------------------------------------

    def test_crud_over_the_server_and_its_gateway_with_structured_errors(self):
        from resonant_api import ApiError

        for over in ("local", "tcp") + (("grpc",) if HAVE_GRPC else ()):
            with self.client("crud " + over, over) as api:
                made = api.GeometryService.CreatePrimitive(kind_id="cone", parameters={"radius": 0.02, "height": 0.05})
                oid = made.object.object_id
                self.assertEqual(made.object.geometry.kind_id, "cone")
                got = api.SceneService.GetObject(object_id=oid)
                self.assertEqual(got.object.revision, made.object.revision)
                with self.assertRaises(ApiError) as e:
                    api.GeometryService.UpdateGeometryParameters(object_id=oid, parameters={"radius": -1})
                self.assertEqual(e.exception.code, "INVALID_ARGUMENT")
                self.assertEqual(e.exception.violations[0][0], "parameters.radius")
                with self.assertRaises(ApiError) as e:
                    api.SceneService.GetObject(object_id="no-such-object")
                self.assertEqual(e.exception.status_name, "NOT_FOUND")
                api.SceneService.DeleteObjects(object_ids=[oid])

    def test_a_dry_run_reports_without_changing(self):
        with self.client("dry") as api:
            before = api.ProjectService.GetProject().project
            plan = api.GeometryService.CreatePrimitive(kind_id="box", header={"dry_run": True})
            self.assertTrue(plan.header.dry_run)
            self.assertEqual(len(plan.changes.created), 1)
            after = api.ProjectService.GetProject().project
            self.assertEqual(after.revision, before.revision)
            self.assertEqual(after.object_count, before.object_count)

    def test_retries_with_an_idempotency_key_apply_once(self):
        with self.client("retry") as api:
            count = api.ProjectService.GetProject().project.object_count
            first = api.GeometryService.CreatePrimitive(kind_id="box", header={"idempotency_key": "make-one-box"})
            again = api.GeometryService.CreatePrimitive(kind_id="box", header={"idempotency_key": "make-one-box"})
            self.assertTrue(again.header.replayed)
            self.assertEqual(first.changes.created[0].id, again.changes.created[0].id)
            self.assertEqual(api.ProjectService.GetProject().project.object_count, count + 1)

    def test_sessions_hold_only_what_they_asked_for_within_the_policy(self):
        from resonant_api import ApiError

        with self.client("reader", permissions=["read"]) as api:
            with self.assertRaises(ApiError) as e:
                api.GeometryService.CreatePrimitive(kind_id="box")
            self.assertEqual(e.exception.code, "PERMISSION_DENIED")
        with self.client("admin please", permissions=["read", "admin"]) as api:
            self.assertEqual(list(api.session.permissions), [1])  # admin is not in this host's policy
        # Files: only names inside the project directory.
        with self.client("files", permissions=["read", "modify", "files"]) as api:
            saved = api.ProjectService.SaveProject(file_name="saved.resonant")
            self.assertEqual(saved.project.file_name, "saved.resonant")
            self.assertTrue((self.dir / "projects" / "saved.resonant").is_file())
            with self.assertRaises(ApiError):
                api.ProjectService.SaveProject(file_name="../escape.resonant")
            self.assertFalse((self.dir / "escape.resonant").exists())

    def test_capabilities_list_every_operation_and_what_is_not_available(self):
        with self.client("caps") as api:
            caps = api.ApplicationService.GetCapabilities()
            ids = {c.capability_id: c for c in caps.capabilities}
            self.assertTrue(ids["solver.acoustic.freefield.analytical"].available)
            self.assertFalse(ids["feature.hardware-outputs"].available)
            self.assertEqual(len(caps.operations), len(resonant_methods(self.contract)))

    # --- several clients ----------------------------------------------------------------------------

    def test_conflicting_edits_from_two_clients(self):
        from resonant_api import ApiError

        with self.client("alice") as alice, self.client("bob") as bob:
            made = alice.GeometryService.CreatePrimitive(kind_id="sphere")
            oid, rev = made.object.object_id, made.object.revision
            alice.SceneService.UpdateObject(object_id=oid, name="Alice's", expected_revision=rev)
            with self.assertRaises(ApiError) as e:
                bob.SceneService.UpdateObject(object_id=oid, name="Bob's", expected_revision=rev)
            self.assertEqual(e.exception.code, "CONFLICT")
            self.assertGreater(e.exception.current_revision, rev)
            self.assertEqual(bob.SceneService.GetObject(object_id=oid).object.name, "Alice's")

    def test_many_clients_at_once_lose_nothing_and_see_one_order(self):
        clients = [self.client(f"worker {k}") for k in range(4)]
        watcher = self.client("watcher")
        start = clients[0].ProjectService.GetProject().project.revision
        seen = []
        ready = threading.Event()

        def watch():
            for item in watcher.subscribe(categories=["EVENT_CATEGORY_SCENE"], include_snapshot=True):
                if item.WhichOneof("item") == "snapshot":
                    ready.set()
                    continue
                if item.WhichOneof("item") == "event" and item.event.type == "scene.object.created":
                    seen.append((item.event.sequence, item.event.source.session_id))
                    if len(seen) >= 100:
                        return

        t = threading.Thread(target=watch, daemon=True)
        t.start()
        self.assertTrue(ready.wait(10))

        def work(api):
            for _ in range(25):
                api.GeometryService.CreatePrimitive(kind_id="box")

        threads = [threading.Thread(target=work, args=(c,)) for c in clients]
        for th in threads:
            th.start()
        for th in threads:
            th.join(60)
        t.join(30)
        self.assertEqual(len(seen), 100)
        self.assertEqual([s for s, _ in seen], sorted(s for s, _ in seen))
        per = {}
        for _, session in seen:
            per[session] = per.get(session, 0) + 1
        self.assertEqual(sorted(per.values()), [25, 25, 25, 25])
        self.assertEqual(clients[0].ProjectService.GetProject().project.revision, start + 100)
        for c in clients + [watcher]:
            c.close()

    def test_a_subscription_resumes_after_a_sequence(self):
        with self.client("resume") as api:
            last = api.EventService.ListEvents(after_sequence=0, limit=1).last_sequence
            api.GeometryService.CreatePrimitive(kind_id="box", name="resumed")
            items = []
            for item in api.subscribe(after_sequence=last, timeout=10):
                items.append(item)
                if item.WhichOneof("item") == "event" and item.event.type == "project.changed":
                    break
            types = [i.event.type for i in items if i.WhichOneof("item") == "event"]
            self.assertIn("scene.object.created", types)

    def test_transactions_commit_once_or_detect_the_conflict(self):
        from resonant_api import ApiError

        with self.client("tx") as api, self.client("other") as other:
            t = api.TransactionService.BeginTransaction(description="two parts").transaction
            api.TransactionService.StageOperations(transaction_id=t.transaction_id, operations=[
                {"operation_id": "a", "create_primitive": {"kind_id": "box", "name": "Part A"}},
                {"operation_id": "b", "create_primitive": {"kind_id": "sphere", "name": "Part B"}},
            ])
            v = api.TransactionService.ValidateTransaction(transaction_id=t.transaction_id)
            self.assertTrue(v.transaction.validation.valid)
            done = api.TransactionService.CommitTransaction(transaction_id=t.transaction_id)
            self.assertEqual(done.transaction.state, 2)  # COMMITTED
            self.assertEqual(len(done.changes.created), 2)
            undo = api.ProjectService.Undo()
            self.assertIn("two parts", undo.undone)
            # Another client changes the project in between: the commit is refused.
            t2 = api.TransactionService.BeginTransaction(description="late").transaction
            api.TransactionService.StageOperations(transaction_id=t2.transaction_id, operations=[{"operation_id": "c", "create_primitive": {"kind_id": "box"}}])
            other.GeometryService.CreatePrimitive(kind_id="box")
            with self.assertRaises(ApiError) as e:
                api.TransactionService.CommitTransaction(transaction_id=t2.transaction_id)
            self.assertEqual(e.exception.code, "CONFLICT")

    # --- jobs and results -----------------------------------------------------------------------------

    def test_a_field_job_streams_its_result(self):
        import numpy as np

        with self.client("field") as api:
            api.ArrayService.CreateArray(count_x=8)
            region = api.SimulationService.CreateFieldRegion(
                name="Plane", kind="FIELD_REGION_KIND_PLANE_XY", count_u=41, count_v=31,
                local_transform={"position_meters": {"z_meters": 0.05}}).region
            plan = api.SimulationService.EstimateAcousticField(region_id=region.object_id).plan
            self.assertTrue(plan.allowed)
            self.assertEqual(plan.sample_points, 41 * 31)
            started = api.SimulationService.StartAcousticFieldSimulation(region_id=region.object_id)
            job = api.wait_for_job(started.job.job_id, 60)
            self.assertEqual(job.state, 6)
            self.assertEqual(len(job.results), 1)
            summary = api.ResultsService.GetResult(result_id=job.results[0].id).result
            self.assertEqual(summary.unit, "Pa")
            self.assertEqual((summary.grid.count_u, summary.grid.count_v), (41, 31))
            self.assertIn("not full-wave", summary.provenance.approximation)
            field = api.read_field_slice(summary.result_id)
            self.assertEqual(field.shape, (41, 31))
            self.assertEqual(field.dtype, np.complex64)
            self.assertAlmostEqual(float(np.abs(field).max()), summary.max_magnitude, places=3)
            coarse = api.read_field_slice(summary.result_id, stride=10)
            self.assertEqual(coarse.shape, (5, 4))
            point = api.ResultsService.ReadFieldSamples(result_id=summary.result_id, points_world_meters=[
                {"x_meters": 0.0, "y_meters": 0.0, "z_meters": 0.05}, {"x_meters": 5.0}]).samples
            self.assertTrue(point[0].inside)
            self.assertFalse(point[1].inside)

    def test_a_job_can_be_waited_for_and_cancelled_jobs_say_so(self):
        from resonant_api import ApiError

        with self.client("jobs") as api:
            run = api.WorkflowService.ExecuteWorkflow(workflow_id="em.dipole-pattern", apply_changes=False)
            job = api.wait_for_job(run.job.job_id, 60)
            self.assertEqual(job.state, 6)  # COMPLETED
            outcome = api.WorkflowService.GetWorkflowRun(job_id=run.job.job_id)
            self.assertTrue(outcome.finished)
            self.assertEqual(outcome.run["status"], "completed")
            with self.assertRaises(ApiError) as e:
                api.JobService.CancelJob(job_id=run.job.job_id)
            self.assertEqual(e.exception.code, "FAILED_PRECONDITION")

    # --- MCP -------------------------------------------------------------------------------------------

    def test_mcp_tools_follow_the_permission_levels(self):
        from resonant_api.mcp import McpAdapter

        with self.client("assistant", permissions=["read"], source_interface="SOURCE_INTERFACE_MCP") as api:
            reader = McpAdapter(api, ("read",))
            names = {t["name"] for t in reader.tools()}
            self.assertIn("get_scene_snapshot", names)
            self.assertNotIn("create_primitive", names)
            for tool in reader.tools():
                self.assertEqual(tool["inputSchema"]["type"], "object")
                self.assertNotIn("header", tool["inputSchema"]["properties"])
            refused = reader.call_tool("create_primitive", {"kind_id": "box"})
            self.assertFalse(refused["ok"])
            self.assertEqual(refused["error"]["code"], "PERMISSION_DENIED")
            ok = reader.call_tool("get_project", {})
            self.assertTrue(ok["ok"])
        with self.client("assistant", permissions=["read", "modify"], source_interface="SOURCE_INTERFACE_MCP") as api:
            writer = McpAdapter(api, ("modify",))
            count = writer.call_tool("get_project")["result"]["project"].get("object_count", 0)
            planned = writer.call_tool("create_primitive", {"kind_id": "box", "dry_run": True})
            self.assertTrue(planned["ok"])
            self.assertEqual(writer.call_tool("get_project")["result"]["project"].get("object_count", 0), count)
            made = writer.call_tool("create_primitive", {"kind_id": "box", "name": "From the assistant"})
            self.assertTrue(made["ok"], made)
            bad = writer.call_tool("create_primitive", {"kind_id": "box", "no_such_field": 1})
            self.assertFalse(bad["ok"])
            self.assertEqual(bad["error"]["code"], "INVALID_ARGUMENT")
            audit = api.AuditService.QueryAudit(operation="GeometryService.CreatePrimitive").records
            self.assertTrue(audit)
            self.assertTrue(all(r.source_interface == 4 for r in audit))  # MCP
            self.assertTrue(all(r.session_id == api.session_id for r in audit))

    # --- in process, latency ------------------------------------------------------------------------------

    def test_the_same_contract_in_process(self):
        try:
            import resonant
            from resonant._native import native
        except ImportError:
            self.skipTest("the resonant package is not importable here")
        if not hasattr(native, "AutomationSession"):
            self.skipTest("this module was built without the automation API")
        from resonant_api import connect

        project = resonant.Project("in process")
        with connect(project=project, client_name="local script", contract=self.contract) as api:
            api.GeometryService.CreatePrimitive(kind_id="box", name="Made in process")
            self.assertEqual([o.name for o in project.objects()], ["Made in process"])

    # --- the built-in server: its session, discovery, streams, the command line ------------------------

    def test_the_server_refuses_a_session_without_the_token(self):
        from resonant_api import ProtocolRefusal, ServerTransport

        for where in ({"socket_path": self.socket}, {"tcp": self.tcp}):
            with ServerTransport(self.contract, token="not the token", **where) as transport, self.assertRaises(ProtocolRefusal) as e:
                transport.unary("/resonant.v1.ApplicationService/GetApplicationInfo", b"")
            self.assertEqual(e.exception.protocol_code, "protocol.unauthenticated")
            self.assertEqual(e.exception.status_name, "UNAUTHENTICATED")
        # A bare connection that sends a call before its Hello is refused too.
        import socket as sockets
        import struct

        frame = self.contract.new("resonant.transport.v2.ClientFrame", request_id=1)
        frame.call.method = "/resonant.v1.ApplicationService/GetApplicationInfo"
        s = sockets.socket(sockets.AF_UNIX, sockets.SOCK_STREAM)
        s.settimeout(10)
        s.connect(self.socket)
        data = frame.SerializeToString()
        s.sendall(struct.pack("<I", len(data)) + data)
        (size,) = struct.unpack("<I", s.recv(4, sockets.MSG_WAITALL))
        reply = self.contract.new("resonant.transport.v2.ServerFrame")
        reply.ParseFromString(s.recv(size, sockets.MSG_WAITALL))
        s.close()
        self.assertEqual(reply.protocol_error.code, "protocol.hello_required")

    def test_discovery_finds_the_running_server_and_what_it_offers(self):
        from resonant_api import ServerTransport, connect, find_servers

        servers = find_servers(str(self.dir / "servers"))
        self.assertEqual(len(servers), 1)
        info = servers[0]
        self.assertEqual(info["pid"], self.host.pid)
        self.assertEqual(info["host"], "headless")
        self.assertEqual(info["socket"], self.socket)
        self.assertEqual(info["tcp"], self.tcp)
        self.assertNotIn("token", info)
        self.assertEqual(os.stat(info["discoveryFile"]).st_mode & 0o777, 0o600)
        with connect(socket_path=info["socket"], token_file=info["tokenFile"], client_name="found", contract=self.contract) as api:
            self.assertEqual(api.transport.hello.host, "headless")
            self.assertEqual(api.transport.hello.server_id, info["serverId"])
        with ServerTransport(self.contract, self.socket, self.token) as transport:
            offered = transport.discover()
        methods = {m.method: m for m in offered.methods}
        self.assertEqual(set(methods), resonant_methods(self.contract))
        self.assertEqual(sorted(offered.permissions), ["execute", "files", "modify", "read"])  # this host allows files, not admin
        for m in offered.methods:
            self.assertEqual(m.allowed, m.permission in offered.permissions, m.method)
        self.assertTrue(methods["/resonant.v1.ProjectService/OpenProject"].allowed)
        self.assertEqual(offered.protocol_version, "2")

    def test_a_stream_closed_early_is_cancelled_and_sessions_are_the_servers(self):
        with self.client("early closer", "tcp") as api:
            stream = api.subscribe(include_snapshot=True)
            first = next(stream)
            self.assertEqual(first.WhichOneof("item"), "snapshot")
            stream.close()  # sends Cancel and closes that stream's own connection
            self.assertTrue(api.ProjectService.GetProject().project.name)
            sessions = {s.client_name: s for s in api.SessionService.ListSessions().sessions}
            self.assertEqual(sessions["early closer"].source_interface, self.contract.enum_value("resonant.v1.SourceInterface", "SOURCE_INTERFACE_REMOTE"))

    def test_the_command_line_calls_the_same_contract(self):
        project = self.dir / "cli.resonant"
        shutil.copy(pathlib.Path(__file__).resolve().parents[2] / "examples" / "accounting" / "a-closed-collision.resonant", project)

        def cli(*args):
            return subprocess.run([HOST, "call", *args], capture_output=True, text=True, timeout=120)

        before = json.loads(cli("SceneService.ListObjects", "{}", "--project", str(project)).stdout)
        made = cli("GeometryService.CreatePrimitive", '{"kind_id": "box", "name": "From the command line"}', "--project", str(project), "--save")
        self.assertEqual(made.returncode, 0, made.stderr)
        self.assertEqual(json.loads(made.stdout)["object"]["name"], "From the command line")
        after = json.loads(cli("SceneService.ListObjects", "{}", "--project", str(project)).stdout)
        self.assertEqual(len(after.get("objects", [])), len(before.get("objects", [])) + 1)
        refused = cli("SceneService.GetObject", '{"object_id": "no-such-object"}')
        self.assertEqual(refused.returncode, 1)
        self.assertEqual(json.loads(refused.stderr)["code"], "ERROR_CODE_NOT_FOUND")
        listed = subprocess.run([HOST, "methods"], capture_output=True, text=True, timeout=60).stdout.split("\n")
        names = {line.split()[0] for line in listed if line.strip()}
        self.assertEqual(names, resonant_methods(self.contract))

    def test_the_desktop_application_serves_the_same_protocol_and_cleans_up_on_a_signal(self):
        """resonant --automation-server: the real window serves the server (socket and loopback TCP),
        is found through its discovery file, applies a change, and on SIGTERM ends with its
        socket, token file and discovery file removed, even with unsaved changes (no prompt)."""
        import signal

        from resonant_api import connect, find_servers

        app_binary = pathlib.Path(HOST).resolve().parents[1] / "main" / "resonant"
        if not app_binary.is_file() or shutil.which("xvfb-run") is None:
            self.skipTest("the desktop application or xvfb-run is not available here")
        runtime = _runtime_dir_whose_socket_fits()
        self.assertLessEqual(len(os.fsencode(runtime / _APP_SOCKET)), _SUN_PATH_MAX,
                             f"the application's socket path would not fit: {runtime / _APP_SOCKET}")
        env = dict(os.environ, XDG_RUNTIME_DIR=str(runtime), QT_QPA_PLATFORM="xcb")
        # The application's own output is kept for the failure message (outside the checked runtime/resonant).
        app_err = open(runtime / "application.err", "w+")
        app = subprocess.Popen(["xvfb-run", "-a", "-s", "-screen 0 1280x800x24", str(app_binary), "--automation-server", "--automation-tcp", "127.0.0.1:0"],
                               stdout=subprocess.PIPE, stderr=app_err, text=True, env=env)
        info = None
        try:
            deadline = time.monotonic() + 120
            while info is None and time.monotonic() < deadline:
                line = app.stdout.readline()
                if not line:
                    break
                if line.startswith("{"):
                    info = json.loads(line)
            if info is None:
                app_err.flush()
                app_err.seek(0)
                said = app_err.read()[-2000:]
            self.assertIsNotNone(info, "the application did not report its automation server"
                                 + (f"; it said:\n{said}" if info is None and said else ""))
            self.assertTrue(info["tcp"].startswith("127.0.0.1:"))
            found = find_servers(str(runtime / "resonant" / "servers"))
            self.assertEqual([s["host"] for s in found], ["gui"])
            self.assertEqual(found[0]["pid"], info["pid"])
            with connect(tcp=info["tcp"], token_file=info["tokenFile"], client_name="desktop check", contract=self.contract) as api:
                self.assertEqual(api.transport.hello.host, "gui")
                made = api.GeometryService.CreatePrimitive(kind_id="sphere", name="Made over TCP")
                self.assertEqual(made.object.name, "Made over TCP")  # an unsaved change in the window
            os.kill(info["pid"], signal.SIGTERM)
            app.wait(60)
            leftovers = sorted(p.name for p in (runtime / "resonant").rglob("*") if p.is_file() or p.is_socket())
            self.assertEqual(leftovers, [])
        finally:
            if app.poll() is None:
                if info:
                    os.kill(info["pid"], signal.SIGKILL)
                app.kill()
                app.wait(10)
            app.stdout.close()
            app_err.close()
            shutil.rmtree(runtime, ignore_errors=True)

    def test_call_latency(self):
        def median_ms(api):
            samples = []
            for _ in range(100):
                t = time.perf_counter()
                api.ProjectService.GetProject()
                samples.append(time.perf_counter() - t)
            return statistics.median(samples) * 1e3

        with self.client("latency", "local") as local:
            local_ms = median_ms(local)
        with self.client("latency", "tcp") as tcp:
            tcp_ms = median_ms(tcp)
        grpc_ms = float("nan")
        if HAVE_GRPC:
            with self.client("latency", "grpc") as remote:
                grpc_ms = median_ms(remote)
        print(f"\n[automation latency] GetProject median: server socket {local_ms:.2f} ms, server TCP {tcp_ms:.2f} ms, "
              f"gRPC gateway {grpc_ms:.2f} ms")
        self.assertLess(local_ms, 50.0)
        self.assertLess(tcp_ms, 50.0)


if __name__ == "__main__":
    unittest.main()
