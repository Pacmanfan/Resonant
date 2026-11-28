// The essential operations, exercised in the running application (REQ-CHAT-20261128-010,
// RES-DIST-016, ADR-000239): what a package must do on a clean machine beyond starting.
//
//   resources        help, examples, demonstrations, the API descriptors, Python and the
//                    command line found relative to the executable; in a package, all inside it
//   physics          four solvers against closed forms (a lumped resonator, a thermoelectric
//                    couple, a Helmholtz resonator, layered conduction), and a field job of the
//                    focused-array example through the job system, its peak at the focus
//   data import      an example's CSV imported into a copy, the original's bytes unchanged
//   save and reopen  the project saved and reopened, identical, the dataset still readable
//   automation       the built-in automation server answering the bundled Python client
//   command line     resonant-automation listing the contract and answering a call
//   MCP              the MCP adapter listing its tools through the server
//
// Nothing here needs the network. Each check reports what it found; a missing Python
// is a skip outside a package and a failure in one.
#pragma once

#include <QString>

#include <vector>

class MainWindow;
struct ResourcePaths;

struct EssentialResult {
    QString name;
    QString status;  // PASS, FAIL, SKIP
    QString detail;
};

// Runs every check in `folder` (created; copies of examples go there).
std::vector<EssentialResult> runEssentialChecks(MainWindow& window, const ResourcePaths& paths, const QString& folder);
