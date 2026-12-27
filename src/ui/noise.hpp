#pragma once

namespace mll {

/// Perlin noise: a random value from about -1 to 1 that changes smoothly from
/// place to place. With time as `z`, it changes smoothly in time too. Repeats
/// itself every 256 steps.
float noise(float x, float y, float z);

}  // namespace mll
