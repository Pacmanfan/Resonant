#!/usr/bin/env python3
"""Checks the layering rules of ADR-000205 on the source tree.

    src/core    includes no Qt header, no OpenGL header, nothing from
                src/render or src/app
    src/render  includes nothing from src/app

and the domain rules of ADR-000210 and later decisions:

    physics domains (acoustics with its manipulators and fdtd solver,
    mechanics, electromagnetics, and since ADR-000336 optics) do not include
    each other; only src/core/coupling may use two domains

the instrument rules of ADR-000213:

    src/core          includes nothing from src/hardware (drivers are registered
                      by the application, the core knows only the abstraction)
    src/hardware      includes no Qt header and nothing from src/render or src/app
    src/core/experiments  includes no physics domain: physical interpretation of
                      measurements belongs to the domains, which may use experiments

the optimization rules of ADR-000214 (and the engine rule of ADR-000220:
src/core/multiphysics, the Coupled Energy-Matter Engine, includes no physics
domain - thermal included - and no coupling; the thermal domain is a domain
like the others; and of ADR-000221: src/core/functional, the functional
structures, includes no physics domain and no coupling - its analyses are
registered in src/core/coupling; and of ADR-000222: src/core/oscillators,
lumped oscillator networks, includes no physics domain and no coupling -
the domains assemble their networks; and of ADR-000244: src/core/dynamics
and src/core/control include no physics domain, no coupling and nothing of
the experiment framework - a controller acts on a model, never on an
instrument; and of ADR-000248: src/core/visualization, the scientific
visualization data model, includes no physics domain, no coupling and nothing
of the experiments, the laboratory or the materials; and of ADR-000258:
src/core/programmable, the description of programmable structures, includes
no physics domain and no coupling - the physics of a configuration is applied
by the domains in coupling; and of ADR-000259:
src/core/computing, the physical computing model, includes no physics domain,
no lumped networks, no coupling and nothing of the experiments - its backends
are in src/core/coupling):

    src/core/optimization includes no physics domain (no acoustics, manipulators,
                      fdtd, solvers, mechanics, electromagnetics, coupling,
                      acoustic_optimization): domains expose themselves through
                      adapters, registered in src/core/coupling
    src/core/acoustic_optimization is part of the acoustic domain

and of ADR-000215: src/core/automation (the workflow engine) includes no
physics domain either; the actions are registered in src/core/coupling.
src/core/help (the help index), src/core/demo (demonstration profiles,
sequences and run manifests) and src/core/plugins (the plugin manager) are
infrastructure: they include no physics domain and no coupling (plugins may
use the automation registries)

the automation rules of ADR-000216 (and ADR-000235: nothing in src/
includes a C++ gRPC header):

    src/core/services   (the application services) includes no protobuf or
                        gRPC header: transports adapt to the services, never
                        the other way round
    src/core            nothing outside src/core/services includes services/
                        (domains and infrastructure do not depend on the
                        application layer)
    src/automation_api  (the protobuf adapter) and src/automation_host include
                        no Qt header and nothing from src/app, src/render or
                        src/hardware

the LumaForge rules of ADR-000337:

    src/lumaforge     includes nothing from src/app or src/hardware; its model
                      (src/lumaforge/model) includes no Qt, OpenGL or render header;
                      only its automation transport (src/lumaforge/automation, no Qt)
                      includes the application services or the automation API
    src/*             nothing outside src/lumaforge includes a LumaForge header
    src/core/archive  includes no physics domain, no coupling, no services
    src/core/fabrication  the same (it takes plain height functions; the
                      application maps its optics onto them), and no Qt

and two build rules: no two sources of one library or test target share a
file name (qmake writes every object of a target into one directory, so
the second would overwrite the first); the same holds for the .proto files,
whose generated objects join the adapter's. And every qmake sub-project
depends, directly or through another, on each sub-project whose build output
it uses - a library it links, generated headers it compiles against
($$OUT_PWD/<path into the other's build directory>) - so a parallel make
never links a target against a library that is still being written
(REQ-CHAT-20261202-001, RES-API-PB-002). project.pro is read as qmake reads
it, in order (`=` replaces, `+=` appends, `-=` removes), with every scope
entered: the build in which every optional sub-project exists.

Exit status 0 when the rules hold, 1 with one line per violation otherwise.
"""
import posixpath
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
INCLUDE = re.compile(r'^\s*#\s*include\s*[<"]([^>"]+)[>"]')

APP_HEADERS = {p.name for p in (ROOT / "src" / "app").glob("*.h")}
HARDWARE_HEADERS = {p.name for p in (ROOT / "src" / "hardware").glob("*.h")}
RENDER_HEADERS = {p.name for p in (ROOT / "src" / "render").glob("*.h")}


def violations():
    found = []
    for path in sorted((ROOT / "src" / "core").rglob("*")):
        if path.suffix not in (".h", ".cpp"):
            continue
        for number, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
            match = INCLUDE.match(line)
            if not match:
                continue
            header = match.group(1)
            name = header.rsplit("/", 1)[-1]
            if re.match(r"Q[A-Z]", name) or header.startswith(("Qt", "GL/", "render/", "app/", "hardware/")) \
                    or name in APP_HEADERS or name in RENDER_HEADERS or name in HARDWARE_HEADERS:
                found.append(f"{path.relative_to(ROOT)}:{number}: the core must not include <{header}>")
    for path in sorted((ROOT / "src" / "render").glob("*")):
        if path.suffix not in (".h", ".cpp"):
            continue
        for number, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
            match = INCLUDE.match(line)
            if match and (match.group(1).startswith("app/") or match.group(1) in APP_HEADERS):
                found.append(f"{path.relative_to(ROOT)}:{number}: the render library must not include <{match.group(1)}>")
    # The hardware library: no Qt, no render, no app.
    for path in sorted((ROOT / "src" / "hardware").glob("*")):
        if path.suffix not in (".h", ".cpp"):
            continue
        for number, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
            match = INCLUDE.match(line)
            if not match:
                continue
            header = match.group(1)
            name = header.rsplit("/", 1)[-1]
            if re.match(r"Q[A-Z]", name) or header.startswith(("Qt", "GL/", "render/", "app/")) \
                    or name in APP_HEADERS or name in RENDER_HEADERS:
                found.append(f"{path.relative_to(ROOT)}:{number}: the hardware library must not include <{header}>")
    # LumaForge (ADR-000337): a standalone application on the shared libraries. Its model has no
    # Qt and no OpenGL; none of it uses the RESONANT application (src/app) or the instrument
    # drivers (src/hardware); and nothing outside src/lumaforge and its tests uses LumaForge.
    lumaforge = ROOT / "src" / "lumaforge"
    LUMAFORGE_TRANSPORT_HEADERS = {p.name for p in (ROOT / "src" / "automation_api").glob("*.h")}
    for path in sorted(lumaforge.rglob("*")):
        if path.suffix not in (".h", ".cpp"):
            continue
        model = path.relative_to(lumaforge).parts[0] == "model"
        transport = path.relative_to(lumaforge).parts[0] == "automation"
        for number, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
            match = INCLUDE.match(line)
            if not match:
                continue
            header = match.group(1)
            name = header.rsplit("/", 1)[-1]
            if header.startswith(("app/", "hardware/")) or name in APP_HEADERS or name in HARDWARE_HEADERS:
                found.append(f"{path.relative_to(ROOT)}:{number}: LumaForge must not include <{header}> "
                             f"(it uses the core and the render library, never the RESONANT application or the drivers)")
            elif (model or transport) and (re.match(r"Q[A-Z]", name) or header.startswith(("Qt", "GL/", "render/")) or name in RENDER_HEADERS):
                found.append(f"{path.relative_to(ROOT)}:{number}: LumaForge's {'model' if model else 'automation transport'} must not "
                             f"include <{header}> (no Qt, no OpenGL)")
            elif not transport and (header.startswith(("services/", "resonant/v1/", "resonant/transport/")) or name in LUMAFORGE_TRANSPORT_HEADERS):
                # REQ-CHAT-20261206-020: LumaForgeService is the one implementation; the transport adapts it.
                found.append(f"{path.relative_to(ROOT)}:{number}: only LumaForge's automation transport (src/lumaforge/automation) may "
                             f"include <{header}> (the application services and the automation API)")
    lumaforge_headers = {p.name for p in lumaforge.rglob("*.h")}
    for top in ("core", "render", "app", "hardware", "main", "automation_api", "automation_host", "python"):
        for path in sorted((ROOT / "src" / top).rglob("*")):
            if path.suffix not in (".h", ".cpp"):
                continue
            for number, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
                match = INCLUDE.match(line)
                if match and (match.group(1).startswith("lumaforge/") or match.group(1).rsplit("/", 1)[-1] in lumaforge_headers):
                    found.append(f"{path.relative_to(ROOT)}:{number}: src/{top} must not include <{match.group(1)}> "
                                 f"(LumaForge builds on the shared libraries; they never depend on it)")
    # The archive (stored ZIP) is infrastructure, and fabrication derives solids from plain height
    # functions: neither includes a physics domain, a coupling or the services (ADR-000337).
    for subsystem in ("archive", "fabrication"):
        for path in sorted((ROOT / "src" / "core" / subsystem).glob("*")):
            if path.suffix not in (".h", ".cpp"):
                continue
            for number, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
                match = INCLUDE.match(line)
                if not match:
                    continue
                if match.group(1).split("/", 1)[0] in ("acoustics", "manipulators", "fdtd", "solvers", "mechanics",
                                                       "electromagnetics", "optics", "thermal", "atomistic", "coupling",
                                                       "services"):
                    found.append(f"{path.relative_to(ROOT)}:{number}: {subsystem} must not include <{match.group(1)}> "
                                 f"(it is shared infrastructure, independent of any physics domain)")
                if match.group(1).startswith(("Q", "qt")):
                    found.append(f"{path.relative_to(ROOT)}:{number}: {subsystem} must not include the Qt header <{match.group(1)}>")
    # The experiment framework is domain independent.
    for path in sorted((ROOT / "src" / "core" / "experiments").glob("*")):
        if path.suffix not in (".h", ".cpp"):
            continue
        for number, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
            match = INCLUDE.match(line)
            if match and match.group(1).split("/", 1)[0] in ("acoustics", "manipulators", "fdtd", "solvers", "mechanics",
                                                             "electromagnetics", "optics", "coupling"):
                found.append(f"{path.relative_to(ROOT)}:{number}: the experiment framework must not include <{match.group(1)}> "
                             f"(a physics domain); put the physical interpretation in the domain")
    # The optimization framework and the workflow engine are domain independent.
    # So is the Coupled Energy-Matter Engine (ADR-000220): src/core/multiphysics orchestrates;
    # the participants that adapt the domains live in src/core/coupling. So are the
    # functional structures (ADR-000221): their analyses are registered in coupling. So is the
    # multiscale model (ADR-000224): its derivations and couplings are in coupling. So is the
    # material state (ADR-000225): its constitutive models are in the domains. So is the
    # accounting framework (ADR-000226): its adapters are in coupling. So is the laboratory
    # (ADR-000227): its physical models are in coupling, its data the experiment framework's. So
    # are the architectures of functionally architected matter (ADR-000228): their analyses are in
    # coupling, the new physics in the domains. So are programmable structures (ADR-000258): the
    # description of components, joints, connections and configurations holds no physics. So are
    # field-programmable constitutive materials (REQ-CHAT-20261128-153): their mechanisms' equations
    # are in the domains and their adapters in coupling. So are distributed physical systems
    # (REQ-CHAT-20261128-173): nodes, couplings and channels are a description; the coupling
    # models' physics is computed in the domains, through coupling.
    for path in sorted(sum((list((ROOT / "src" / "core" / d).glob("*")) for d in ("optimization", "automation", "help", "demo", "plugins",
                                                                                "multiphysics", "functional", "oscillators", "multiscale",
                                                                                "materialstate", "accounting", "laboratory", "matter",
                                                                                "programmable", "fpcm", "distributed")), [])):
        if path.suffix not in (".h", ".cpp"):
            continue
        for number, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
            match = INCLUDE.match(line)
            if match and match.group(1).split("/", 1)[0] in ("acoustics", "manipulators", "fdtd", "solvers", "mechanics",
                                                             "electromagnetics", "optics", "thermal", "atomistic", "coupling", "acoustic_optimization"):
                found.append(f"{path.relative_to(ROOT)}:{number}: {path.parent.name} must not include <{match.group(1)}> "
                             f"(a physics domain); put the physics in the domain's adapter or action")
    # The description of engineered wave structures (ADR-000241): unit cells, lattices, assemblies,
    # reciprocal paths and band structures hold no physics; each wave domain applies its own
    # equations to them, and the analyses are registered in coupling.
    for path in sorted((ROOT / "src" / "core" / "metastructure").glob("*")):
        if path.suffix not in (".h", ".cpp"):
            continue
        for number, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
            match = INCLUDE.match(line)
            if match and match.group(1).split("/", 1)[0] in ("acoustics", "manipulators", "fdtd", "solvers", "mechanics",
                                                             "electromagnetics", "optics", "thermal", "atomistic", "coupling",
                                                             "acoustic_optimization"):
                found.append(f"{path.relative_to(ROOT)}:{number}: metastructure must not include <{match.group(1)}> "
                             f"(a physics domain); the domain applies its equations to the description")
    # Dynamics and control (ADR-000244): the state model, the integrators and the control
    # module (trackers, controllers, estimators, sensor and actuator models) hold no physics
    # and act on models only. They include no physics domain and no coupling, and nothing of
    # the experiment framework: no controller can reach an instrument or a hardware output.
    for module in ("dynamics", "control"):
        for path in sorted((ROOT / "src" / "core" / module).glob("*")):
            if path.suffix not in (".h", ".cpp"):
                continue
            for number, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
                match = INCLUDE.match(line)
                if match and match.group(1).split("/", 1)[0] in ("acoustics", "manipulators", "fdtd", "solvers", "mechanics",
                                                                 "electromagnetics", "optics", "thermal", "atomistic", "coupling",
                                                                 "acoustic_optimization", "experiments", "laboratory"):
                    found.append(f"{path.relative_to(ROOT)}:{number}: {module} must not include <{match.group(1)}> "
                                 f"(dynamics and control act on models: no physics domain, no instrument)")
    # The scientific visualization data model (ADR-000248): datasets, geometry, derived
    # quantities, sampling and their JSON form hold no physics. They include no physics domain,
    # no coupling and nothing of the experiment framework or the laboratory: the results of all
    # of them are mapped onto the model by the adapters in src/core/coupling.
    for path in sorted((ROOT / "src" / "core" / "visualization").glob("*")):
        if path.suffix not in (".h", ".cpp"):
            continue
        for number, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
            match = INCLUDE.match(line)
            if match and match.group(1).split("/", 1)[0] in ("acoustics", "manipulators", "fdtd", "solvers", "mechanics",
                                                             "electromagnetics", "optics", "thermal", "atomistic", "coupling",
                                                             "acoustic_optimization", "experiments", "laboratory", "matter",
                                                             "materials", "multiphysics", "conversion"):
                found.append(f"{path.relative_to(ROOT)}:{number}: visualization must not include <{match.group(1)}> "
                             f"(the data model knows no physics; map results onto it in src/core/coupling)")
    # Physical information processing (ADR-000259): the data model of a physical computing design
    # (task, network, encodings, readouts, references, benchmarks) holds no physics. It includes no
    # physics domain, no coupling and nothing of the experiment framework: the backends that turn
    # a configuration into a solver's model live in src/core/coupling.
    for path in sorted((ROOT / "src" / "core" / "computing").glob("*")):
        if path.suffix not in (".h", ".cpp"):
            continue
        for number, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
            match = INCLUDE.match(line)
            if match and match.group(1).split("/", 1)[0] in ("acoustics", "manipulators", "fdtd", "solvers", "mechanics",
                                                             "electromagnetics", "optics", "thermal", "atomistic", "coupling",
                                                             "acoustic_optimization", "experiments", "materials", "multiphysics",
                                                             "conversion", "oscillators"):
                found.append(f"{path.relative_to(ROOT)}:{number}: computing must not include <{match.group(1)}> "
                             f"(the physical computing model knows no physics; its backends are in src/core/coupling)")
    # Domains do not include each other.
    domains = {"acoustics": "acoustic", "manipulators": "acoustic", "fdtd": "acoustic", "solvers": "acoustic",
               "acoustic_optimization": "acoustic",
               "mechanics": "mechanical", "electromagnetics": "electromagnetic", "thermal": "thermal", "atomistic": "atomistic",
               "optics": "optical"}
    for path in sorted((ROOT / "src" / "core").rglob("*")):
        if path.suffix not in (".h", ".cpp"):
            continue
        module = path.relative_to(ROOT / "src" / "core").parts[0]
        own = domains.get(module)
        if own is None:
            continue
        for number, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
            match = INCLUDE.match(line)
            if not match:
                continue
            other = domains.get(match.group(1).split("/", 1)[0])
            if other is not None and other != own:
                found.append(f"{path.relative_to(ROOT)}:{number}: the {own} domain must not include <{match.group(1)}> "
                             f"(the {other} domain); put cross-domain code in src/core/coupling")
    # The application services: no transport types.
    for path in sorted((ROOT / "src" / "core").rglob("*")):
        if path.suffix not in (".h", ".cpp"):
            continue
        module = path.relative_to(ROOT / "src" / "core").parts[0]
        for number, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
            match = INCLUDE.match(line)
            if not match:
                continue
            header = match.group(1)
            if header.startswith(("google/protobuf", "grpc", "grpcpp", "resonant/v1/", "resonant/transport/")) or header.endswith(".pb.h"):
                found.append(f"{path.relative_to(ROOT)}:{number}: the core must not include <{header}> (a transport type); "
                             f"adapt in src/automation_api")
            elif module != "services" and header.startswith("services/"):
                found.append(f"{path.relative_to(ROOT)}:{number}: {module} must not include <{header}> "
                             f"(the application services are a layer above the domains)")
    for directory in ("automation_api", "automation_host"):
        for path in sorted((ROOT / "src" / directory).glob("*")):
            if path.suffix not in (".h", ".cpp"):
                continue
            for number, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
                match = INCLUDE.match(line)
                if not match:
                    continue
                header = match.group(1)
                name = header.rsplit("/", 1)[-1]
                if re.match(r"Q[A-Z]", name) or header.startswith(("Qt", "GL/", "render/", "app/", "hardware/")) \
                        or name in APP_HEADERS or name in RENDER_HEADERS or name in HARDWARE_HEADERS:
                    found.append(f"{path.relative_to(ROOT)}:{number}: src/{directory} must not include <{header}>")
    # No C++ gRPC anywhere in the application (ADR-000235, RES-API-SRV-006): the built-in
    # automation server serves every client; gRPC is only the optional Python gateway.
    for path in sorted((ROOT / "src").rglob("*")):
        if path.suffix not in (".h", ".cpp", ".cu"):
            continue
        for number, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
            match = INCLUDE.match(line)
            if match and match.group(1).startswith(("grpc/", "grpcpp/", "grpc++/")):
                found.append(f"{path.relative_to(ROOT)}:{number}: <{match.group(1)}>: Resonant uses no C++ gRPC "
                             f"(ADR-000235; the built-in automation server serves every client)")
    # .proto basenames are unique, and differ from the adapter's own sources.
    adapter = {p.stem: p for p in (ROOT / "src" / "automation_api").glob("*.cpp")}
    protos = {}
    for path in sorted((ROOT / "proto").rglob("*.proto")):
        stem = path.stem
        if stem in protos:
            found.append(f"{path.relative_to(ROOT)}: has the same file name as {protos[stem].relative_to(ROOT)}; "
                         f"their generated objects would overwrite each other in the qmake build")
        elif stem + ".pb" in adapter:
            found.append(f"{path.relative_to(ROOT)}: its generated object would collide with src/automation_api/{stem}.pb.cpp")
        protos.setdefault(stem, path)
    # Unique source file names per target.
    for target in (ROOT / "src" / "core", ROOT / "src" / "hardware", ROOT / "src" / "render", ROOT / "src" / "app",
                   ROOT / "src" / "automation_api", ROOT / "tests" / "core", ROOT / "tests" / "app"):
        seen = {}
        for path in sorted(target.rglob("*.cpp")):
            if path.name in seen:
                found.append(f"{path.relative_to(ROOT)}: has the same file name as {seen[path.name].relative_to(ROOT)} in the "
                             f"same target; qmake would overwrite one object file with the other")
            seen.setdefault(path.name, path)
    found.extend(qmake_build_order())
    return found


QMAKE_STATEMENT = re.compile(r"^(SUBDIRS|[A-Za-z_]\w*\.(?:file|subdir|depends))\s*([-+*]?=)\s*(.*)$")
QMAKE_SCOPE_PREFIX = re.compile(r"^!?[\w.|]+(?:\([^()]*\))?\s*:\s*")
OUT_PWD_REFERENCE = re.compile(r"\$\$(?:\{OUT_PWD\}|OUT_PWD)((?:/[^\s/\"'\\()$]+)*)")


def qmake_lines(path):
    """The logical lines of a qmake file: comments removed, continuations joined."""
    lines, pending = [], ""
    for raw in path.read_text(encoding="utf-8").splitlines():
        line = raw.split("#", 1)[0].rstrip()
        if line.endswith("\\"):
            pending += line[:-1] + " "
            continue
        lines.append((pending + line).strip())
        pending = ""
    if pending.strip():
        lines.append(pending.strip())
    return [line for line in lines if line]


def qmake_assign(values, operator, words):
    if operator == "=":
        return list(words)
    if operator == "-=":
        return [value for value in values if value not in words]
    if operator == "*=":
        return values + [word for word in words if word not in values]
    return values + list(words)


def qmake_subdirs(project):
    """SUBDIRS and the .file / .subdir / .depends of each entry, evaluated in order.
    Every scope is entered: its condition is taken as met."""
    subdirs, attributes = [], {}
    for line in qmake_lines(project):
        line = line.lstrip("}").strip()
        if line.endswith("{"):
            line = line[:-1].strip()
        statement = QMAKE_STATEMENT.match(line)
        while not statement:
            prefix = QMAKE_SCOPE_PREFIX.match(line)
            if not prefix:
                break
            line = line[prefix.end():]
            statement = QMAKE_STATEMENT.match(line)
        if not statement:
            continue
        name, operator, value = statement.groups()
        words = value.split()
        if name == "SUBDIRS":
            subdirs = qmake_assign(subdirs, operator, words)
        else:
            entry, attribute = name.split(".", 1)
            current = attributes.setdefault(entry, {}).get(attribute, [])
            attributes[entry][attribute] = qmake_assign(current, operator, words)
    return subdirs, attributes


def qmake_build_order():
    """Every sub-project of project.pro is built after each one whose output it uses."""
    project = ROOT / "project.pro"
    if not project.exists():
        return []
    found = []
    subdirs, attributes = qmake_subdirs(project)
    files, directories = {}, {}
    for entry in subdirs:
        given = attributes.get(entry, {})
        if given.get("file"):
            file = Path(given["file"][0])
        else:
            directory = Path(given["subdir"][0]) if given.get("subdir") else Path(entry)
            file = directory / (directory.name + ".pro")
        files[entry] = file
        directories[entry] = file.parent.as_posix()

    def built_in(path):
        """The sub-project whose build directory holds `path` (the most specific one)."""
        owners = [entry for entry, directory in directories.items()
                  if path == directory or path.startswith(directory + "/")]
        return max(owners, key=lambda entry: len(directories[entry]), default=None)

    def before(entry, seen=None):
        """Every sub-project make builds before `entry` (its depends, transitively)."""
        seen = set() if seen is None else seen
        for dependency in attributes.get(entry, {}).get("depends", []):
            if dependency not in seen:
                seen.add(dependency)
                before(dependency, seen)
        return seen

    for entry in subdirs:
        file = ROOT / files[entry]
        if not file.exists():
            found.append(f"project.pro: sub-project {entry}: {files[entry].as_posix()} does not exist")
            continue
        uses = {}
        for line in qmake_lines(file):
            for match in OUT_PWD_REFERENCE.finditer(line):
                path = posixpath.normpath(posixpath.join(directories[entry], match.group(1).lstrip("/")))
                producer = built_in(path)
                if producer and producer != entry:
                    uses.setdefault(producer, match.group(0))
        ordered = before(entry)
        for producer, reference in sorted(uses.items()):
            if producer not in ordered:
                found.append(f"project.pro: {entry} ({files[entry].as_posix()}) uses {reference} from {producer} but "
                             f"does not depend on it; a parallel make can build {entry} before {producer} has "
                             f"written it (add `{entry}.depends += {producer}` after {entry}.depends is set)")
    return found


def main():
    found = violations()
    for line in found:
        print(line)
    print(f"layering: {'PASS' if not found else 'FAIL'} ({len(found)} violation(s))")
    return 1 if found else 0


if __name__ == "__main__":
    sys.exit(main())
