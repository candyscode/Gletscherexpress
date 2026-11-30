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
class UAnimSequence;

namespace GECrowd
{
	/** Erzeugt eine Figur am Elternteil (relativ), gibt die Wurzel-Komponente zurück (nullptr, wenn Inhalte fehlen).
	 *  Alle Komponenten werden in OutComponents eingetragen (UPROPERTY-Liste des Besitzers, gegen GC). */
	USceneComponent* SpawnPerson(AActor* Owner, USceneComponent* Parent, const FTransform& Relative, FRandomStream& Rng,
		TArray<TObjectPtr<USceneComponent>>& OutComponents, UAnimSequence** OutIdle = nullptr, UAnimSequence** OutWalk = nullptr);

	/** Führungsskelett (Wurzel aus SpawnPerson) auf eine Animation umschalten (Gehen/Stehen), Abspielrate z. B. Zeitraffer. */
	void SetAnimation(USceneComponent* Root, UAnimSequence* Anim, float PlayRate);

	/** Detailstufe: Animation und Komponenten-Tick einer Figur an/aus (weit weg oder außer Sicht -> aus). */
	void SetActive(USceneComponent* Root, bool bActive);

	/** Prüfaufbau: jede neue Figur bekommt einen Rucksack. */
	extern bool bForceBackpack;

	/** true, wenn die Crowd-Inhalte im Projekt vorhanden sind. */
	bool IsAvailable();
}
