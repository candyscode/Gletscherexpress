// Gletscherexpress – Störungsverwaltung und Störprotokoll
#pragma once

#include "SimTypes.h"

#include <deque>
#include <string>
#include <vector>

namespace gex
{
struct FaultDef
{
	int Code = 0;
	const char* Text = "";
	Reaction Effect = Reaction::Info;
};

struct FaultStatus
{
	FaultDef Def;
	bool Active = false;         // Ursache steht an
	bool Unacknowledged = false; // noch nicht quittiert
	double Since = 0.0;          // Zeitpunkt "kommt"

	bool IsPending() const { return Active || Unacknowledged; }
};

struct LogEntry
{
	double Time = 0.0;
	int Code = 0;        // 0 = Betriebsmeldung
	std::string Event;   // KOMMT, GEHT, QUITT, INFO
	std::string Text;
};

class FaultManager
{
public:
	FaultManager();

	// Meldet den aktuellen Zustand der Ursache. Gibt true zurück, wenn die Ursache neu ansteht (Flanke).
	bool Update(int code, bool cause, double time);
	void AcknowledgeAll(double time);
	void Clear();

	bool IsPending(int code) const;
	bool AnyPending() const;
	bool AnyPendingAtLeast(Reaction minimum) const;

	const FaultDef* Find(int code) const;
	const std::vector<FaultStatus>& All() const { return Faults; }
	const std::deque<LogEntry>& Log() const { return Entries; }
	void AddLog(double time, int code, const char* event, const std::string& text);

	static constexpr std::size_t MaxLogEntries = 300;

private:
	FaultStatus* FindMutable(int code);

	std::vector<FaultStatus> Faults;
	std::deque<LogEntry> Entries;
};
} // namespace gex
