#pragma once

#include <optional>
#include <string>
#include <string_view>

#include "Engine/ModHooks/StaticModelSource.h"
#include "Utility/Memory/Blob.h"

#include "ModelPackages.h"

/**
 * Parses a binary glTF 2.0 file with the subset used by mod models.
 *
 * Accepted: one embedded buffer, triangle primitives with POSITION, NORMAL, TEXCOORD_0 and indices, scene nodes with
 * translation and rotation only, materials with base color, normal and metallic-roughness PNG images, and no
 * extensions. Indices are expanded into triangle lists. Vertices are converted to engine model space: glTF
 * (x, y, z) becomes (x, -z, y). The returned model keeps the placement in its position, heading, scale and solid
 * fields, so the caller applies the world transform and all instances of a file can share one mesh.
 *
 * @param data                      GLB file contents.
 * @param placement                 Position, heading and scale of the model.
 * @param sourcePath                Path used in diagnostics of the returned PNG blobs.
 * @param[out] error                Set to a human readable failure reason on failure, if not null.
 * @return                          Parsed model, or nothing if the file is invalid or uses unsupported features.
 */
std::optional<StaticModel> parseGlbModel(const Blob &data, const ModelPlacement &placement, std::string_view sourcePath,
                                         std::string *error = nullptr);
