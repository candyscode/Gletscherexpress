// Grafik-Qualitätsstufen (zur Laufzeit umschaltbar, Taste F7 bzw. Startoption -GEQuality=0..2):
//   0 Ultra  : Lumen mit Hardware-Raytracing und Hit Lighting, Raytracing-Schatten, volle Auflösung (Projektstandard)
//   1 Hoch   : Lumen Hardware-Raytracing, virtuelle Schattenkarten statt Raytracing-Schatten, Lumen-Qualität 1,
//              Skalierung 3, TSR ab 67 % Auflösung
//   2 Mittel : wie Hoch, aber Lumen-Qualität 1, Skalierung 2, TSR ab 50 % Auflösung
// Standard im Spiel: Hoch (sieht in den Stationen wie Ultra aus, doppelte Bildrate); Ultra für Standbilder.
// Messung (RTX 5080, Talbahnsteig 1080p): Raytracing-Schatten der ~25 Hallenleuchten kosten ~23 ms, Lumen-Qualität 4
// weitere ~10 ms (Compute-Warteschlange) - Scriptsench.ps1.
// Die Auflösungsangabe gilt relativ zur Ausgabe (bei 4K: 67 % = 1440p intern, TSR rechnet hoch).
#pragma once

#include "CoreMinimal.h"

namespace GEQuality
{
	constexpr int32 NumLevels = 3;
	constexpr int32 DefaultLevel = 1;
	/** Stellt die Stufe ein; ScreenScale multipliziert die Bildauflösung zusätzlich (Messlauf: 2 = 4K-Last im 1080p-Fenster). */
	void Apply(int32 Level, float ScreenScale = 1.0f);
	const TCHAR* Name(int32 Level);
	/** Interne Renderauflösung der Stufe in Prozent der Ausgabe. */
	float ScreenPercentage(int32 Level);
}
