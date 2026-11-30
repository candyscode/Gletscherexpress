// Erzeugt von Scripts/blender/build_world.py - nicht von Hand ändern.
// Bahnhofsuhren: Bahnsteig-Index (Station * 2 + Seite, wie Platforms in GERailwayActor), Mitte des
// Zifferblatts in Blender-Koordinaten des Bahnsteig-Meshes [m], Blickrichtung (Blender-y-Vorzeichen).
#pragma once

namespace GEStationClocks
{
	struct FClock { int Platform; double X, Y, Z; double FacingY; };
	inline constexpr FClock Clocks[] = {
		{0, 0.2863, 6.8245, 4.1504, -1.0},
		{1, 0.2863, -3.6245, 4.1504, 1.0},
		{2, 23.2784, 5.3795, 8.9061, -1.0},
		{2, 23.2784, 5.5205, 8.9061, 1.0},
		{3, 23.2784, -3.4205, 8.9061, -1.0},
		{3, 23.2784, -3.2795, 8.9061, 1.0},
	};
}
