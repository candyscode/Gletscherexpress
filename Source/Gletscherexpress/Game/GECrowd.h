// Fahrgäste aus "City Sample Crowds" (Fab, Epic): Figuren werden aus Einzelteilen zusammengesetzt
// (Basisskelett mit Idle-Animation als Führung, Körper/Kleidung/MetaHuman-Gesicht per Leader-Pose, Haar- und
// Bart-Karten sowie Rucksack als statische Meshes am Kopf- bzw. Wirbelsäulenknochen).
// Inhalte liegen in /Game/CitySampleCrowd (nicht im Git). Fehlen sie, wird nichts erzeugt.
#pragma once

#include "CoreMinimal.h"
#include "Math/RandomStream.h"

class AActor;
class USceneComponent;
class USkeletalMeshComponent;

namespace GECrowd
{
	/** Erzeugt eine Figur am Elternteil (relativ), gibt die Wurzel-Komponente zurück (nullptr, wenn Inhalte fehlen).
	 *  Alle Komponenten werden in OutComponents eingetragen (UPROPERTY-Liste des Besitzers, gegen GC). */
	USceneComponent* SpawnPerson(AActor* Owner, USceneComponent* Parent, const FTransform& Relative, FRandomStream& Rng,
		TArray<TObjectPtr<USceneComponent>>& OutComponents);

	/** Prüfaufbau: jede neue Figur bekommt einen Rucksack. */
	extern bool bForceBackpack;

	/** true, wenn die Crowd-Inhalte im Projekt vorhanden sind. */
	bool IsAvailable();
}
