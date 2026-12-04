// The steps that join a mission's workshop to its battle session, shared by the Unreal client
// (FGearboundBattleState) and the MissionReplay parity group, so the replay checks the client's own code path
// against shared/test-fixtures/mission_replay_cases.json. They mirror flutter/lib/features/workshop/workshop_screen.dart:
// at a wave start the workshop locks and its board drives the session, opening soldiers enter before wave 1, and
// at each intermission the cleared wave's reward is paid into the workshop once.
#pragma once

#include "GearboundCore/BattleSession.h"
#include "GearboundCore/Export.h"
#include "GearboundCore/SharedJson.h"
#include "GearboundCore/Workshop.h"

#include <string>
#include <vector>

namespace gearbound::core::mission_flow
{
	/// Wave start, before the session starts: locks the workshop (returning any gear in hand) and hands its board
	/// to the session. Flutter shares one board and calls refreshNetwork; the result is the same. False outside
	/// preparation and intermission.
	GEARBOUNDCORE_API bool HandOverBoard(WorkshopController& workshop, BattleSession& session);

	/// Adds the opening soldiers (OpeningSoldier i in lanes[i]) before wave 1, in preparation only. Returns the
	/// soldiers actually added, in order.
	GEARBOUNDCORE_API std::vector<Combatant> DeployOpeningSoldiers(BattleSession& session, const std::vector<int>& lanes);

	/// Once per cleared wave: pays the session's lastWaveReward into the workshop and reopens it for building.
	/// intermissionsHandled counts the intermissions already paid. True when it ran.
	GEARBOUNDCORE_API bool BeginIntermission(WorkshopController& workshop, const BattleSession& session, int& intermissionsHandled);

	/// Stars for a finished mission: 0 unless it is a victory, then 3 at fortress health 75+, 2 at 40+, else 1.
	GEARBOUNDCORE_API int Stars(BattlePhase phase, int fortressHealth);

	// The mission state recorded in mission_replay_cases.json, so every replay (the core parity group and the
	// Unreal client test Gearbound.Client.MissionReplay) compares the same fields.

	/// "preparation", "combat", "intermission", "victory" or "defeat" (Dart BattlePhase.name).
	GEARBOUNDCORE_API const char* PhaseName(BattlePhase phase);
	/// The state at a wave's end: phase, waveIndex, ticks, fortress, heroSp, scrapReward, battleScrap and every
	/// living unit as [id, lane, positionMm, health], sorted by id.
	GEARBOUNDCORE_API JsonValue WaveEndState(const BattleSession& session, const WorkshopController& workshop);
	/// The board as "definitionId@x,y tN" rows, sorted by row then column.
	GEARBOUNDCORE_API std::vector<std::string> BoardRows(const GearBoard& board);
}
