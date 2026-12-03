// Gear board and power-network rules, ported from unity/Assets/Game/Core/GearNetwork.cs.
// Graph rules only: orthogonal links need reciprocal ports, one core per component, odd loops jam.
#pragma once

#include "GearboundCore/Export.h"

#include <map>
#include <string>
#include <utility>
#include <vector>

namespace gearbound::core
{
	enum class Direction { North, East, South, West };
	enum class GearKind { Core, Transmission, Booster, Output };
	enum class GearOutputKind { None, SpawnInfantry, FireProjectile };
	enum class NetworkState { Unpowered, Powered, Jammed, Conflicted };

	inline constexpr Direction AllDirections[] = { Direction::North, Direction::East, Direction::South, Direction::West };

	struct GEARBOUNDCORE_API GearNode
	{
		std::string id;
		std::string definitionId;
		GearKind kind = GearKind::Transmission;
		int tier = 1;
		GearOutputKind outputKind = GearOutputKind::None;
		int targetLane = 1;
		int x = 0;
		int y = 0;
		int rotationQuarterTurns = 0;
		int baseIntervalTicks = 0;
		/// Ports in the gear's own frame, as a bit per Direction.
		unsigned localPorts = 0;
		/// Turret outputs only: damage and speed of each fired projectile.
		int projectileDamage = 0;
		int projectileSpeedMmPerTick = 0;

		bool HasPort(Direction worldDirection) const;
		void RotateClockwise() { rotationQuarterTurns = (rotationQuarterTurns + 1) % 4; }
	};

	/// Options for MakeGear; mirrors the optional arguments of the C# GearNode constructor.
	struct GEARBOUNDCORE_API GearOptions
	{
		int baseIntervalTicks = 0;
		int rotationQuarterTurns = 0;
		std::string definitionId;
		int tier = 1;
		GearOutputKind outputKind = GearOutputKind::None;
		int targetLane = 1;
		int projectileDamage = 0;
		int projectileSpeedMmPerTick = 0;
	};

	/// Builds a gear. Returns false with an error when tier, lane or projectile stats are invalid.
	GEARBOUNDCORE_API bool MakeGear(const std::string& id, GearKind kind, int x, int y, const std::vector<Direction>& ports,
		const GearOptions& options, GearNode& out, std::string& error);

	/// A tier-1 gear with all four ports and no output, for tests and scenario boards.
	GEARBOUNDCORE_API GearNode MakeOpenGear(const std::string& id, GearKind kind, int x, int y, int baseIntervalTicks = 0);

	class GEARBOUNDCORE_API GearBoard
	{
	public:
		explicit GearBoard(int inWidth = 5, int inHeight = 5, int inMaxCores = 1)
			: width(inWidth), height(inHeight), maxCores(inMaxCores) {}

		int Width() const { return width; }
		int Height() const { return height; }
		int MaxCores() const { return maxCores; }
		/// Installed gears in placement order. Rules that need an order sort explicitly.
		const std::vector<GearNode>& Nodes() const { return nodes; }

		bool TryPlace(const GearNode& node, std::string& error);
		bool TryPlace(const GearNode& node) { std::string ignored; return TryPlace(node, ignored); }
		bool RemoveAt(int x, int y);
		const GearNode* At(int x, int y) const;
		GearNode* At(int x, int y);

		/// Merges two matching gears into one of the next tier at the row-major first cell.
		bool TryMerge(int x1, int y1, int x2, int y2, int maxTier, int nextTierBaseIntervalTicks, GearNode& merged, std::string& error);

	private:
		int width;
		int height;
		int maxCores;
		std::vector<GearNode> nodes;
	};

	struct GEARBOUNDCORE_API GearNodeResult
	{
		std::string id;
		NetworkState state = NetworkState::Unpowered;
		int rotationParity = -1;
		int boosterBonusPercent = 0;
		int effectiveIntervalTicks = 0;
	};

	struct GEARBOUNDCORE_API GearNetworkResult
	{
		std::map<std::string, GearNodeResult> nodes;
		std::vector<std::pair<std::string, std::string>> edges;

		const GearNodeResult* Find(const std::string& id) const
		{
			const auto it = nodes.find(id);
			return it == nodes.end() ? nullptr : &it->second;
		}
	};

	/// Rebuilds connectivity, power state, rotation parity and boosted output intervals. Booster values must be non-negative.
	GEARBOUNDCORE_API GearNetworkResult RebuildNetwork(const GearBoard& board, int boosterEachPercent = 10, int boosterCapPercent = 30);
}
