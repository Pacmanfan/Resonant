#pragma once

// JSON form of visualization datasets (REQ-CHAT-20261128-012, RES-VIS-011, ADR-000248):
// {"format": "resonant.vis-dataset", "version": 1, "type": "field" | "particles", ...}.
//
// Everything is written: the metadata with its unknowns and derivation, the geometry with its
// connectivity, regions and features, the layout, the mask, the categories and every value in
// its stored type (float32 values are written exactly and read back to the same bits; complex
// values as interleaved real and imaginary parts; non-finite values as "nan", "inf", "-inf").
// A dataset read back owns its values (the solver's memory is not in the file).

#include "foundation/Result.h"
#include "visualization/FieldDataset.h"
#include "visualization/ParticleDataset.h"

#include <nlohmann/json.hpp>

namespace resonant::visualization {

inline constexpr int kDatasetFormatVersion = 1;

nlohmann::json toJson(const Metadata& metadata);
Result<Metadata> metadataFromJson(const nlohmann::json& value);
nlohmann::json toJson(const Geometry& geometry);
Result<Geometry> geometryFromJson(const nlohmann::json& value);
nlohmann::json toJson(const FieldDataset& dataset);
Result<FieldDataset> fieldDatasetFromJson(const nlohmann::json& value);
nlohmann::json toJson(const ParticleDataset& dataset);
Result<ParticleDataset> particleDatasetFromJson(const nlohmann::json& value);

}  // namespace resonant::visualization
