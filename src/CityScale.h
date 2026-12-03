// Copyright © 2008-2026 Pioneer Developers. See AUTHORS.txt for details
// Licensed under the terms of the GPL v3. See licenses/GPL-3.txt

#ifndef _CITYSCALE_H
#define _CITYSCALE_H

// Compile-time constants shared by the city plan (CityLayout) and the city's
// buildings and ground (CityOnPlanet). The city-scale factors of
// docs/investigations/city-scale-blueprint.md will live here too; they are
// developer-controlled, so changing them needs a rebuild and a restart.
namespace CityScale {
	// CityLayoutScale (S_l): the plan's cell size, and the per-cell metre
	// thresholds that go with it (slopes, lookup and light grid cells, the
	// garden rims). The city's shape constants stay in absolute metres. 1.0
	// leaves every cell as it was tuned.
	inline constexpr double CityLayoutScale = 1.0;

	// The plan's cell size (m). CityLayout::CELL aliases it, and
	// CityOnPlanet::CELLSIZE is the same size in whole metres.
	inline constexpr double CELL = 50.0 * CityLayoutScale;

	// CityViewScale (S_v): the draw, fade and culling distances of a city's
	// ground, buildings, night lights and forcefields. 1.0 leaves every
	// distance as it was tuned.
	inline constexpr double CityViewScale = 1.0;

	// CityBuildingScale (S_b): the width, depth and height of a city's
	// buildings, and of their collision meshes, which are built from scaled
	// vertices rather than a scaled transform (Geom holds no scale, and
	// matrix4x4::Inverse() is only valid without one). 1.0 leaves every
	// building as it was modelled.
	inline constexpr double CityBuildingScale = 1.0;
}

#endif /* _CITYSCALE_H */
