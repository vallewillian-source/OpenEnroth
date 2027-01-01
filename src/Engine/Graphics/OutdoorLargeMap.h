#pragma once

#include "Library/Geometry/Vec.h"

class Blob;
struct OutdoorLocation;

/**
 * Checks whether an uncompressed ODM file is a large map written by the 1567 Castelo generator.
 *
 * @param odmBlob                       Uncompressed ODM file contents.
 * @return                              Whether the ODM is a large map.
 */
bool isLargeOutdoorMap(const Blob &odmBlob);

/**
 * Reads the new game start point stored in a large map ODM header.
 *
 * @param odmBlob                       Uncompressed ODM file contents.
 * @param[out] startPos                 Where a new party starts, in world units.
 * @param[out] startYaw                 Starting view yaw.
 * @return                              Whether the ODM is a large map and carries a start point.
 */
bool readLargeOutdoorMapStart(const Blob &odmBlob, Vec3f *startPos, int *startYaw);

/**
 * Replaces the outdoor location with the contents of a large ODM file.
 *
 * @param odmBlob                       Uncompressed ODM file contents.
 * @param dst                           Location to fill.
 */
void reconstructLargeOutdoorMap(const Blob &odmBlob, OutdoorLocation *dst);
