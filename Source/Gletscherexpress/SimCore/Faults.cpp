#include "Faults.h"

namespace gex
{
FaultManager::FaultManager()
{
	const FaultDef defs[] = {
		{FaultCode::NotHaltPult, "Not-Halt am Steuerpult betätigt", Reaction::Sicherheitsbremse},
		{FaultCode::NotHaltFahrzeug, "Not-Halt im Fahrzeug betätigt", Reaction::Sicherheitsbremse},
		{FaultCode::Fahrkurve, "Fahrkurvenüberwachung: Geschwindigkeit über Überwachungskurve", Reaction::Sicherheitsbremse},
		{FaultCode::UeberdrehzahlAntrieb, "Überdrehzahl Antrieb (> 110 %)", Reaction::Sicherheitsbremse},
		{FaultCode::UeberdrehzahlFahrzeug, "Übergeschwindigkeit Fahrzeug (> 120 %)", Reaction::Schienenbremse},
		{FaultCode::Endfeld, "Endfeldüberwachung: Haltepunkt überfahren", Reaction::Sicherheitsbremse},
		{FaultCode::TuerZug1, "Türüberwachung Zug 1: Tür nicht verriegelt", Reaction::Betriebshalt},
		{FaultCode::TuerZug2, "Türüberwachung Zug 2: Tür nicht verriegelt", Reaction::Betriebshalt},
		{FaultCode::Seillage, "Seillageüberwachung angesprochen", Reaction::Sicherheitsbremse},
		{FaultCode::Seilschlupf, "Seilschlupf auf der Treibscheibe", Reaction::Schienenbremse},
		{FaultCode::Positionsvergleich, "Positionsvergleich Geber 1/2 außerhalb Toleranz", Reaction::Betriebshalt},
		{FaultCode::Umrichter, "Umrichterstörung Hauptantrieb", Reaction::Antriebsabschaltung},
		{FaultCode::Fahrgastnotruf, "Fahrgastnotruf aus dem Fahrzeug", Reaction::Startsperre},
		{FaultCode::Prellbock, "Fahrzeug am Prellbock", Reaction::Sicherheitsbremse},
	};
	for (const FaultDef& def : defs)
	{
		FaultStatus status;
		status.Def = def;
		Faults.push_back(status);
	}
}

FaultStatus* FaultManager::FindMutable(int code)
{
	for (FaultStatus& status : Faults)
	{
		if (status.Def.Code == code)
		{
			return &status;
		}
	}
	return nullptr;
}

const FaultDef* FaultManager::Find(int code) const
{
	for (const FaultStatus& status : Faults)
	{
		if (status.Def.Code == code)
		{
			return &status.Def;
		}
	}
	return nullptr;
}

bool FaultManager::Update(int code, bool cause, double time)
{
	FaultStatus* status = FindMutable(code);
	if (!status)
	{
		return false;
	}
	if (cause && !status->Active)
	{
		status->Active = true;
		status->Unacknowledged = true;
		status->Since = time;
		AddLog(time, code, "KOMMT", status->Def.Text);
		return true;
	}
	if (!cause && status->Active)
	{
		status->Active = false;
		AddLog(time, code, "GEHT", status->Def.Text);
	}
	return false;
}

void FaultManager::AcknowledgeAll(double time)
{
	for (FaultStatus& status : Faults)
	{
		if (status.Unacknowledged)
		{
			status.Unacknowledged = false;
			AddLog(time, status.Def.Code, "QUITT", status.Def.Text);
		}
	}
}

void FaultManager::Clear()
{
	for (FaultStatus& status : Faults)
	{
		status.Active = false;
		status.Unacknowledged = false;
	}
	Entries.clear();
}

bool FaultManager::IsPending(int code) const
{
	for (const FaultStatus& status : Faults)
	{
		if (status.Def.Code == code)
		{
			return status.IsPending();
		}
	}
	return false;
}

bool FaultManager::AnyPending() const
{
	for (const FaultStatus& status : Faults)
	{
		if (status.IsPending())
		{
			return true;
		}
	}
	return false;
}

bool FaultManager::AnyPendingAtLeast(Reaction minimum) const
{
	for (const FaultStatus& status : Faults)
	{
		if (status.IsPending() && static_cast<int>(status.Def.Effect) >= static_cast<int>(minimum))
		{
			return true;
		}
	}
	return false;
}

void FaultManager::AddLog(double time, int code, const char* event, const std::string& text)
{
	LogEntry entry;
	entry.Time = time;
	entry.Code = code;
	entry.Event = event;
	entry.Text = text;
	Entries.push_back(entry);
	while (Entries.size() > MaxLogEntries)
	{
		Entries.pop_front();
	}
}
} // namespace gex
