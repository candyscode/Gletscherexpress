#include "Game/GEQuality.h"

#include "HAL/IConsoleManager.h"

namespace
{
void SetCVar(const TCHAR* Name, float Value)
{
	if (IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(Name))
	{
		V->Set(Value, ECVF_SetByCode);   // höher als die Projekteinstellungen (DefaultEngine.ini), sonst wirkungslos
	}
}
}

const TCHAR* GEQuality::Name(int32 Level)
{
	switch (Level)
	{
	case 0: return TEXT("Ultra");
	case 1: return TEXT("Hoch");
	default: return TEXT("Mittel");
	}
}

float GEQuality::ScreenPercentage(int32 Level)
{
	return Level == 0 ? 100.0f : (Level == 1 ? 67.0f : 50.0f);
}

void GEQuality::Apply(int32 Level, float ScreenScale)
{
	Level = FMath::Clamp(Level, 0, NumLevels - 1);
	const int32 Sg = Level == 0 ? 4 : (Level == 1 ? 3 : 2);
	for (const TCHAR* G : {TEXT("sg.ShadowQuality"), TEXT("sg.GlobalIlluminationQuality"), TEXT("sg.ReflectionQuality"),
			 TEXT("sg.EffectsQuality"), TEXT("sg.PostProcessQuality"), TEXT("sg.ViewDistanceQuality")})
	{
		SetCVar(G, static_cast<float>(Sg));
	}
	// Lumen immer mit Hardware-Raytracing (Software-Lumen verlor das indirekte Licht an der Holzdecke der Talhalle);
	// Hit Lighting nur Ultra
	SetCVar(TEXT("r.Lumen.HardwareRayTracing"), 1.0f);
	SetCVar(TEXT("r.Lumen.HardwareRayTracing.LightingMode"), Level == 0 ? 2.0f : 0.0f);
	SetCVar(TEXT("r.Lumen.Reflections.DownsampleFactor"), Level == 0 ? 1.0f : 2.0f);
	// Schatten: Raytracing nur Ultra, sonst virtuelle Schattenkarten (zwischengespeichert, viel billiger)
	SetCVar(TEXT("r.RayTracing.Shadows"), Level == 0 ? 1.0f : 0.0f);
	// Auflösung: TSR rechnet von der internen Auflösung hoch
	SetCVar(TEXT("r.ScreenPercentage"), ScreenPercentage(Level) * ScreenScale);
	UE_LOG(LogTemp, Log, TEXT("GEQuality: Stufe %s, Bildauflösung %.0f %%"), Name(Level), ScreenPercentage(Level) * ScreenScale);
}
