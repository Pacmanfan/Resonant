// Demonstration packages (RES-DEMO-030, ADR-000310): a demonstration exported with what it needs to
// run on another installation - its definition (profile and sequence), its configuration (the
// projects it opens, which hold its geometry and its material references), its datasets, its
// visualization and camera settings (in the definition, and the camera bookmarks it names), its
// narration and sounds, its documentation - and the asset manifest (package.json) that says for
// every file what it is, where it comes from, under which terms it may be passed on and its
// SHA-256, and for every file left out why.
//
// Licensing and provenance: the application's own resources are passed on under Resonant's licence.
// The user's own files (outside the application's resources) and datasets their profile marks as
// not redistributable are left out unless the user explicitly authorizes them, and the
// authorization is recorded. A left-out file is listed by its name, role and SHA-256, never by
// where it lies on the user's machine.
//
// A package is a folder. Importing checks it (every listed file present with its SHA-256, no path
// leaving the package, the demonstration loading through the migrations) and copies only the listed
// files into the user's demonstrations folder. Files only: nothing here runs a demonstration.
#pragma once

#include "demo/Demo.h"
#include "foundation/Result.h"

#include <nlohmann/json.hpp>

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace resonant::demo {

inline constexpr const char* kPackageFormat = "resonant.demo-package";
inline constexpr const char* kPackageManifest = "package.json";

// One file of a package, as the asset manifest describes it.
struct PackageAsset {
    std::string path;          // in the package, relative, with '/'
    std::string role;          // packageRoles()
    std::string origin;        // resources (the application's own), user (the user's own file), package (came with an imported package)
    std::string provenance;    // measured, synthetic, computed, supplied, unstated (datasets), application (the application's own files)
    std::string licence;       // the terms it is passed on under; empty: not stated
    bool redistributable = true;
    std::string referencedBy;  // what names it: the profile, a step of the sequence, a project
    bool included = true;
    std::string reason;        // why it was left out
    std::string note;          // for example: its references were rewritten to the package's paths
    std::string sha256;
    std::uint64_t bytes = 0;
    // Where it is read from when the package is written. Never recorded: it may be a private path.
    std::filesystem::path source;
    // The text written in its place (the definition, a project whose references were rewritten,
    // the camera bookmarks); empty: the file is copied as it is.
    std::optional<std::string> content;
};
// definition (the profile), sequence, configuration (a project: geometry, materials, settings),
// dataset, narration (a recorded voice-over), sound, camera (the bookmarks its camera steps name),
// component (a reusable component its `use` steps and `set` annotations name, RES-DEMO-029),
// documentation, script, workflow, file (another file a step names).
const std::vector<std::string>& packageRoles();
nlohmann::json toJson(const PackageAsset& asset);

struct PackageOptions {
    // The explicit authorization to include the user's own files and the datasets the profile marks as
    // not redistributable. Without it they are listed and left out.
    bool includePrivate = false;
    std::string authorization;  // who authorized it, and on which terms; required with includePrivate
    std::string applicationVersion;
    std::string createdUtc;
    // Folders of the user's own reusable components, searched after the demonstration's and the resources'
    // demos/components (their files are the user's own: they need the authorization).
    std::vector<std::filesystem::path> componentFolders;
};

// What a package of a demonstration holds, before anything is written.
struct PackagePlan {
    LoadedDemo demo;
    std::vector<PackageAsset> assets;  // included and left out
    PackageOptions options;
    nlohmann::json contents = nlohmann::json::object();  // what it holds, by part of the request (geometry, materials, ...)
    // The files the user must authorize before they are included (their own, or not redistributable).
    std::vector<const PackageAsset*> needingAuthorization() const;
    std::vector<const PackageAsset*> leftOut() const;
};

// Plans the package of `demo`. `resources` is the application's resource root (its files are
// Resonant's own); `bookmarks` the library's camera bookmarks (those the sequence's camera steps
// name are packaged). Fails only when the demonstration cannot be packaged at all.
Result<PackagePlan> planPackage(const LoadedDemo& demo, const std::filesystem::path& resources, const std::vector<CameraBookmark>& bookmarks,
                                const PackageOptions& options);
// The asset manifest of a plan (what package.json holds).
nlohmann::json packageManifest(const PackagePlan& plan);
// Writes the package into `folder`, which must not exist or be empty: the included files, README.md
// and package.json. Returns the manifest written.
Result<nlohmann::json> writePackage(const PackagePlan& plan, const std::filesystem::path& folder);

// A package as it was found.
struct PackageCheck {
    nlohmann::json manifest;
    std::string demonstration, name;
    std::vector<std::string> files;     // the files the manifest lists as included
    std::vector<std::string> warnings;  // files left out by the exporter, files the manifest does not list
    MigrationRecord migration;          // of package.json
};
// Checks a package: its manifest (through the migrations), every listed file inside the package and
// with its size and SHA-256, and the demonstration loading from it with no error.
Result<PackageCheck> checkPackage(const std::filesystem::path& folder);

// Imports a package into `demonstrations` (the user's demonstrations folder) as
// <demonstrations>/<id>, after checking it; only the files its manifest lists are copied. Refused: a
// demonstration id among `takenIds` (the application's own), or one already imported unless `replace`.
Result<std::filesystem::path> importPackage(const std::filesystem::path& folder, const std::filesystem::path& demonstrations,
                                            const std::vector<std::string>& takenIds, bool replace);

// Adds the imported demonstrations under `demonstrations` to a library: origin "imported", root its
// folder; the package's camera bookmarks become its sequence's own. An id the library already has is
// reported and not loaded.
void addImportedDemonstrations(DemoLibrary& library, const std::filesystem::path& demonstrations);

}  // namespace resonant::demo
