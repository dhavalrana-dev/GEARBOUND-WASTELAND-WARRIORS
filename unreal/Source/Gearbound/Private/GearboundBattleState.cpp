#include "GearboundBattleState.h"

#include "GearboundArt.h"

#include <algorithm>

using namespace gearbound::core;

namespace
{
	/// The benchmark board: every review gear family powered from the Wayfarer core, with outputs on all three
	/// lanes (rows map to lanes through gear_rules.json "outputLaneByRow").
	struct FBoardEntry
	{
		const char* DefinitionId;
		int X;
		int Y;
		int Tier;
	};

	constexpr FBoardEntry BenchmarkBoard[] = {
		{ "core.wayfarer", 0, 2, 1 },
		{ "boost.ratchet", 1, 2, 1 },
		{ "unit.rivetguard", 2, 2, 1 },
		{ "turret.spark", 1, 1, 2 },
		{ "drive.coupler", 1, 3, 1 },
		{ "turret.spark", 1, 4, 1 },
		{ "unit.rivetguard", 2, 1, 1 },
	};

	const GearDefinition* FindGear(const std::vector<GearDefinition>& Gears, const std::string& Id)
	{
		for (const GearDefinition& Gear : Gears)
			if (Gear.id == Id) return &Gear;
		return nullptr;
	}
}

bool FGearboundBattleState::Load(std::string& Error)
{
	std::string GearsJson, RulesJson, EnemiesJson, MissionJson, ProjectionJson;
	if (!UGearboundArt::LoadShared(TEXT("art/projection.json"), ProjectionJson)
		|| !UGearboundArt::LoadShared(TEXT("gears/starter_gears.json"), GearsJson)
		|| !UGearboundArt::LoadShared(TEXT("configs/gear_rules.json"), RulesJson)
		|| !UGearboundArt::LoadShared(TEXT("enemies/enemies.json"), EnemiesJson)
		|| !UGearboundArt::LoadShared(TEXT("waves/copperwash_01.json"), MissionJson))
	{
		Error = "Runtime data is missing; run tools/build/sync_unreal_runtime.py and rebuild.";
		return false;
	}
	std::vector<EnemyDefinition> Enemies;
	MissionDefinition Mission;
	if (!gearbound::core::LaneProjection::Load(ProjectionJson, Projection, Error) || !LoadGears(GearsJson, Gears, Error) || !WorkshopRules::Load(RulesJson, Rules, Error)
		|| !LoadCombatRules(RulesJson, CombatRules, Error) || !LoadEnemies(EnemiesJson, Enemies, Error)
		|| !LoadMission(MissionJson, Mission, Error))
		return false;
	MissionId = Mission.missionId;
	Waves.clear();
	for (const AuthoredWave& Authored : Mission.waves)
	{
		WaveDefinition Wave;
		if (!BuildWave(Authored, Enemies, Wave, Error)) return false;
		Waves.push_back(std::move(Wave));
	}
	if (Waves.empty())
	{
		Error = "The mission has no waves.";
		return false;
	}
	if (Projection.LaneCount() < 3)
	{
		Error = "projection.json needs a lane for every combat lane.";
		return false;
	}
	return true;
}

bool FGearboundBattleState::Restart(std::string& Error)
{
	GearBoard Board;
	int Number = 1;
	for (const FBoardEntry& Entry : BenchmarkBoard)
	{
		const GearDefinition* Gear = FindGear(Gears, Entry.DefinitionId);
		if (Gear == nullptr)
		{
			Error = std::string("Unknown gear ") + Entry.DefinitionId;
			return false;
		}
		GearOptions Options;
		Options.baseIntervalTicks = Gear->baseIntervalTicks == 0 ? 0 : Rules.IntervalFor(Gear->baseIntervalTicks, Entry.Tier);
		Options.definitionId = Gear->id;
		Options.tier = Entry.Tier;
		Options.outputKind = Gear->OutputKind();
		Options.targetLane = Rules.LaneForRow(Entry.Y);
		Options.projectileDamage = Gear->projectileDamage;
		Options.projectileSpeedMmPerTick = Gear->projectileSpeedMmPerTick;
		GearNode Node;
		if (!MakeGear(Gear->id + "#" + std::to_string(Number++), Gear->Kind(), Entry.X, Entry.Y, Gear->ports, Options, Node, Error)
			|| !Board.TryPlace(Node, Error))
			return false;
	}
	GearNetworkResult Network = RebuildNetwork(Board);
	BattleSessionOptions Options;
	Options.combat = CombatSimulation(100, WorldLengthMm, CombatRules);
	Session = std::make_unique<BattleSession>(std::move(Board), std::move(Network), Waves, std::move(Options));
	Remainder = 0;
	PreviousPositionMm.clear();
	Effects.clear();
	PhaseSeconds = 0;
	ManualHoldTicks = 0;
	++Attempt;
	return true;
}

void FGearboundBattleState::Advance(double DeltaSeconds)
{
	if (!Session) return;
	for (FGearboundEffect& Effect : Effects) Effect.AgeSeconds += static_cast<float>(DeltaSeconds);
	Effects.erase(std::remove_if(Effects.begin(), Effects.end(), [](const FGearboundEffect& E) { return E.Progress() >= 1.f; }), Effects.end());

	const BattlePhase Phase = Session->Phase();
	if (Phase != BattlePhase::Combat)
	{
		PhaseSeconds += DeltaSeconds;
		const double Wait = Phase == BattlePhase::Preparation ? 1.5 : Phase == BattlePhase::Intermission ? 2.5 : 4.0;
		if (PhaseSeconds < Wait) return;
		if (Phase == BattlePhase::Victory || Phase == BattlePhase::Defeat)
		{
			std::string Error;
			Restart(Error);
			return;
		}
		Session->Start();
		PhaseSeconds = 0;
		Remainder = 0;
		return;
	}

	// At most a quarter second of catch-up per frame, as in the Flutter client.
	Remainder = FMath::Min(Remainder + DeltaSeconds, 0.25);
	const double Step = 1.0 / TicksPerSecond;
	while (Remainder >= Step && Session->Phase() == BattlePhase::Combat)
	{
		StepTick();
		Remainder -= Step;
	}
	if (Session->Phase() != BattlePhase::Combat) Remainder = 0;
}

void FGearboundBattleState::StepTick()
{
	CombatSimulation& Combat = Session->Combat();
	std::map<int, int> HealthBefore;
	PreviousPositionMm.clear();
	for (const Combatant& Unit : Combat.Combatants())
	{
		HealthBefore[Unit.id] = Unit.health;
		PreviousPositionMm[Unit.id] = Unit.positionMm;
	}
	std::vector<Projectile> ProjectilesBefore = Combat.Projectiles();

	DriveHero();
	Session->Tick();

	// Same effect rules as flutter/lib/game/gearbound_game.dart.
	for (const Projectile& Shot : ProjectilesBefore)
	{
		const bool Alive = std::any_of(Combat.Projectiles().begin(), Combat.Projectiles().end(), [&](const Projectile& P) { return P.id == Shot.id; });
		if (!Alive && Shot.positionMm + Shot.speedMmPerTick < Combat.WorldLengthMm())
			AddEffect("projectile_impact", Shot.lane, Shot.positionMm + Shot.speedMmPerTick);
	}
	for (const Combatant& Unit : Combat.Combatants())
	{
		const auto Before = HealthBefore.find(Unit.id);
		if (Before == HealthBefore.end()) AddEffect("unit_deploy", Unit.lane, Unit.positionMm);
		else if (Unit.health < Before->second) AddEffect(Unit.IsAlive() ? "melee_hit" : "enemy_defeat", Unit.lane, Unit.positionMm);
	}
}

void FGearboundBattleState::DriveHero()
{
	if (ManualHoldTicks > 0)
	{
		--ManualHoldTicks;
		return;
	}
	const CombatSimulation& Combat = Session->Combat();
	if (Session->SpecialReady()) Session->UseHeroSpecial();
	if (Session->ElapsedTicks() % TicksPerSecond != 0) return;
	// Demo driver: follow the living enemy closest to the fortress.
	const Combatant* Target = nullptr;
	for (const Combatant& Unit : Combat.Combatants())
		if (Unit.faction == CombatFaction::Enemy && Unit.IsAlive() && (Target == nullptr || Unit.positionMm < Target->positionMm))
			Target = &Unit;
	const Combatant* Hero = Combat.Find(Session->HeroId());
	if (Target != nullptr && Hero != nullptr && Hero->IsAlive() && Hero->lane != Target->lane)
		Session->MoveHeroToLane(Target->lane);
}

bool FGearboundBattleState::CommandHeroLane(int Lane)
{
	if (!Session || Session->Phase() != BattlePhase::Combat) return false;
	ManualHoldTicks = 5 * TicksPerSecond;
	return Session->MoveHeroToLane(Lane);
}

bool FGearboundBattleState::CommandSpecial()
{
	return Session && Session->UseHeroSpecial();
}

void FGearboundBattleState::AddEffect(const char* Kind, int Lane, int PositionMm)
{
	Effects.push_back({ Kind, Lane, PositionMm, 0.f });
	if (Effects.size() > 24) Effects.erase(Effects.begin(), Effects.end() - 24);
}

double FGearboundBattleState::InterpolatedPositionMm(const Combatant& Unit) const
{
	const auto Previous = PreviousPositionMm.find(Unit.id);
	if (Previous == PreviousPositionMm.end() || !Session || Session->Phase() != BattlePhase::Combat) return Unit.positionMm;
	return FMath::Lerp(static_cast<double>(Previous->second), static_cast<double>(Unit.positionMm), FMath::Clamp(Alpha(), 0.0, 1.0));
}
