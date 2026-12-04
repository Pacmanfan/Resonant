// Demonstration versioning (RES-DEMO-030, ADR-000310): every demonstration file format has a
// version, the history of its versions, and a chain of migrations from each older version to the
// one this application writes. An older file is read through the chain (in memory; the file is
// not changed); `resonant --migrate-demo` writes the migrated file. A file of a version older than
// the oldest supported, or newer than the current (written by a newer Resonant), is refused with
// the reason. Data only: nothing here depends on a physics module.
#pragma once

#include "foundation/Result.h"

#include <nlohmann/json.hpp>

#include <string>
#include <string_view>
#include <vector>

namespace resonant::demo {

// One version of a format: when and by which request it came, and what it changed.
struct SchemaRevision {
    int version = 0;
    std::string date;     // YYYY-MM-DD
    std::string request;  // the request that introduced it
    std::string summary;  // what changed against the version before
};

// A demonstration file format: the version this application writes, the oldest it reads (through
// the migrations), and its history.
struct SchemaInfo {
    std::string format;
    int current = 1;
    int oldest = 1;
    std::vector<SchemaRevision> history;
};

// The demonstration formats: profile, sequence, tour, camera bookmarks, package, run manifest.
const std::vector<SchemaInfo>& demonstrationSchemas();
const SchemaInfo* findSchema(std::string_view format);
// The version this application writes for a format (0: not a demonstration format).
int currentSchemaVersion(std::string_view format);

// What reading a document through the migrations changed.
struct MigrationRecord {
    std::string format;
    int from = 0, to = 0;
    std::vector<std::string> changes;   // one line per change, in the order made
    std::vector<std::string> warnings;  // what the author should check (an origin the old file did not state)
    bool migrated() const { return from != to; }
};
nlohmann::json toJson(const MigrationRecord& m);

// Brings a document up to the version this application writes for its format, in place: each
// migration of the chain (version n to n + 1) runs in order. A document of another format than
// `expectedFormat`, without a version, of a version older than the oldest supported or newer than
// the current is refused with the reason. A document already current is left as it is.
Result<MigrationRecord> migrateDocument(nlohmann::ordered_json& document, std::string_view expectedFormat);
Result<MigrationRecord> migrateDocument(nlohmann::json& document, std::string_view expectedFormat);

// The migration of a file's text, as `resonant --migrate-demo` makes it: the format is read from
// the document; the keys keep their order, and the text keeps its indentation, its line end and
// whether it escapes non-ASCII characters, so a migrated file differs from the original only where
// the migration changed it. `text` is empty when the document was already current.
struct TextMigration {
    MigrationRecord record;
    std::string text;
};
Result<TextMigration> migrateText(const std::string& text);

}  // namespace resonant::demo
