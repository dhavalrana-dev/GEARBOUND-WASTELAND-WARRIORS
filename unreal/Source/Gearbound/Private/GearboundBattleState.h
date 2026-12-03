// The ART-B benchmark mission: a fixed demo board, the copperwash_01 waves and a GearboundCore::BattleSession
// stepped at the fixed 30 Hz tick. Plain C++ so the reflected headers stay free of core types.
#pragma once

#include "CoreMinimal.h"
#include "GearboundCore/BattleSession.h"
#include "GearboundCore/GearNetwork.h"
#include "GearboundCore/Projection.h"
#include "GearboundCore/SharedData.h"
#include "GearboundCore/Workshop.h"

#include <map>
#include <memory>
#include <string>
#include <vector>

struct FGearboundEffect
{
	/// fx_<Kind>_v001: melee_hit, projectile_impact, enemy_defeat or unit_deploy.
	std::string Kind;
	int Lane = 0;
	int PositionMm = 0;
	float AgeSeconds = 0;

	static constexpr float LifetimeSeconds = 0.3f;
	float Progress() const { return FMath::Clamp(AgeSeconds / LifetimeSeconds, 0.f, 1.f); }
};

struct FGearboundBattleState
{
	static constexpr int TicksPerSecond = 30;
	static constexpr int WorldLengthMm = 10000;

	std::vector<gearbound::core::GearDefinition> Gears;
	gearbound::core::WorkshopRules Rules;
	gearbound::core::CombatRules CombatRules;
	std::vector<gearbound::core::WaveDefinition> Waves;
	std::string MissionId;
	/// Lane projection from shared/art/projection.json, the same contract Flutter uses.
	gearbound::core::LaneProjection Projection;
	std::unique_ptr<gearbound::core::BattleSession> Session;

	/// Seconds of simulation not yet stepped; also the interpolation alpha between the last two ticks.
	double Remainder = 0;
	/// Positions before the last tick, for interpolating movement between 30 Hz ticks.
	std::map<int, int> PreviousPositionMm;
	std::vector<FGearboundEffect> Effects;
	/// Real seconds spent in the current preparation, intermission or result screen.
	double PhaseSeconds = 0;
	int Attempt = 0;
	/// Ticks left before the demo driver steers the hero again after a player lane command.
	int ManualHoldTicks = 0;

	/// Player commands from the HUD. Both go through the session's own validation.
	bool CommandHeroLane(int Lane);
	bool CommandSpecial();

	/// Loads shared data from RuntimeData/shared. False with an error when a file is missing or invalid.
	bool Load(std::string& Error);
	/// Starts a fresh session on the benchmark board.
	bool Restart(std::string& Error);
	/// Advances real time: steps ticks at 30 Hz during combat and records effects; the demo driver starts
	/// waves and restarts the mission after a result so the benchmark runs unattended.
	void Advance(double DeltaSeconds);

	double Alpha() const { return Remainder * TicksPerSecond; }
	double InterpolatedPositionMm(const gearbound::core::Combatant& Unit) const;

private:
	void StepTick();
	void DriveHero();
	void AddEffect(const char* Kind, int Lane, int PositionMm);
};
