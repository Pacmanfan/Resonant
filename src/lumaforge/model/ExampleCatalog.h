// The example library's catalogue (REQ-CHAT-20261206-013, RES-LUMA-016).
//
// `<examples>/catalog.json` lists the examples with what the gallery shows: name,
// description, difficulty, light source, optical type, what it teaches and a thumbnail.
// An example is a folder-form project beside the catalogue. Opening one gives an untitled
// copy with a new id, so the original stays protected; saving the copy asks for a new place.
// An entry whose status is "in-preparation" has no project yet: the gallery shows it as such
// and it cannot be opened. A finished example's entry also holds its recipe and its expected
// metrics (ExampleBuilder), which make it a regression test.
#pragma once

#include "LumaPackage.h"

#include <nlohmann/json.hpp>

#include <filesystem>
#include <string>
#include <vector>

namespace lumaforge {

struct ExampleEntry {
    std::string id, name, category, description, difficulty, light, opticalType;
    std::vector<std::string> learn;
    std::string thumbnail;  // relative to the catalogue's folder; empty: none
    std::string folder;     // the project folder, relative to the catalogue's folder
    std::string status = "available";  // available | in-preparation
    std::string statusNote;
    nlohmann::json recipe;    // how the example is made (ExampleBuilder); null: none
    nlohmann::json expected;  // the versioned expected metrics and tolerances; null: none
    bool available() const { return status == "available"; }
};

struct ExampleCatalog {
    std::filesystem::path root;
    std::vector<ExampleEntry> entries;
    const ExampleEntry* find(const std::string& id) const;
    nlohmann::json toJson() const;
};

Result<ExampleCatalog> loadExampleCatalog(const std::filesystem::path& root);
// An untitled copy of the example `id`: a new id, "origin": "example:<id>", the example's name.
Result<LoadedLumaProject> openExampleCopy(const ExampleCatalog& catalog, const std::string& id);

}  // namespace lumaforge
