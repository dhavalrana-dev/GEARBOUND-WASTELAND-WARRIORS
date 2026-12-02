#include "GearboundCore/GearNetwork.h"

#include <algorithm>
#include <deque>
#include <unordered_map>
#include <unordered_set>

namespace gearbound::core
{
	namespace
	{
		unsigned PortBit(Direction direction) { return 1u << static_cast<unsigned>(direction); }

		struct NetworkStep
		{
			Direction direction;
			int dx;
			int dy;
		};

		constexpr NetworkStep NetworkSteps[] = {
			{ Direction::North, 0, -1 }, { Direction::East, 1, 0 }, { Direction::South, 0, 1 }, { Direction::West, -1, 0 },
		};

		bool RowMajorLess(const GearNode* a, const GearNode* b)
		{
			return a->y != b->y ? a->y < b->y : a->x < b->x;
		}
	}

	bool GearNode::HasPort(Direction worldDirection) const
	{
		const int local = (static_cast<int>(worldDirection) - rotationQuarterTurns + 4) % 4;
		return (localPorts & PortBit(static_cast<Direction>(local))) != 0;
	}

	bool MakeGear(const std::string& id, GearKind kind, int x, int y, const std::vector<Direction>& ports,
		const GearOptions& options, GearNode& out, std::string& error)
	{
		if (options.outputKind == GearOutputKind::FireProjectile && (options.projectileDamage < 1 || options.projectileSpeedMmPerTick < 1))
		{
			error = "Projectile outputs need positive damage and speed.";
			return false;
		}
		if (id.empty()) { error = "Gear ID is required."; return false; }
		if (options.tier < 1) { error = "Gear tier must be at least 1."; return false; }
		if (options.targetLane < 0 || options.targetLane > 2) { error = "Target lane must be 0-2."; return false; }

		GearNode node;
		node.id = id;
		node.definitionId = options.definitionId.empty() ? id : options.definitionId;
		node.kind = kind;
		node.tier = options.tier;
		node.outputKind = options.outputKind;
		node.targetLane = options.targetLane;
		node.x = x;
		node.y = y;
		node.baseIntervalTicks = options.baseIntervalTicks;
		node.rotationQuarterTurns = ((options.rotationQuarterTurns % 4) + 4) % 4;
		node.projectileDamage = options.projectileDamage;
		node.projectileSpeedMmPerTick = options.projectileSpeedMmPerTick;
		for (const Direction port : ports) node.localPorts |= PortBit(port);
		out = std::move(node);
		error.clear();
		return true;
	}

	GearNode MakeOpenGear(const std::string& id, GearKind kind, int x, int y, int baseIntervalTicks)
	{
		GearNode node;
		node.id = id;
		node.definitionId = id;
		node.kind = kind;
		node.x = x;
		node.y = y;
		node.baseIntervalTicks = baseIntervalTicks;
		node.localPorts = 0xFu;
		return node;
	}

	bool GearBoard::TryPlace(const GearNode& node, std::string& error)
	{
		if (node.x < 0 || node.y < 0 || node.x >= width || node.y >= height) { error = "Cell is outside the board."; return false; }
		if (At(node.x, node.y) != nullptr) { error = "Cell is occupied."; return false; }
		for (const GearNode& existing : nodes)
			if (existing.id == node.id) { error = "Gear ID is already installed."; return false; }
		if (node.kind == GearKind::Core)
		{
			const auto cores = std::count_if(nodes.begin(), nodes.end(), [](const GearNode& existing) { return existing.kind == GearKind::Core; });
			if (cores >= maxCores) { error = "Board core limit is reached."; return false; }
		}
		nodes.push_back(node);
		error.clear();
		return true;
	}

	bool GearBoard::RemoveAt(int x, int y)
	{
		const auto it = std::find_if(nodes.begin(), nodes.end(), [x, y](const GearNode& node) { return node.x == x && node.y == y; });
		if (it == nodes.end()) return false;
		nodes.erase(it);
		return true;
	}

	const GearNode* GearBoard::At(int x, int y) const
	{
		for (const GearNode& node : nodes)
			if (node.x == x && node.y == y) return &node;
		return nullptr;
	}

	GearNode* GearBoard::At(int x, int y)
	{
		for (GearNode& node : nodes)
			if (node.x == x && node.y == y) return &node;
		return nullptr;
	}

	bool GearBoard::TryMerge(int x1, int y1, int x2, int y2, int maxTier, int nextTierBaseIntervalTicks, GearNode& merged, std::string& error)
	{
		const GearNode* first = At(x1, y1);
		const GearNode* second = At(x2, y2);
		if (first == nullptr || second == nullptr) { error = "Both merge cells must contain a gear."; return false; }
		if (first == second) { error = "A gear cannot merge with itself."; return false; }
		if (first->kind == GearKind::Core || second->kind == GearKind::Core) { error = "Power cores cannot be merged."; return false; }
		if (first->definitionId != second->definitionId || first->kind != second->kind || first->tier != second->tier)
		{
			error = "Gears must have the same definition and tier.";
			return false;
		}
		if (maxTier < 1 || first->tier >= maxTier) { error = "Gear is already at maximum tier."; return false; }
		if (nextTierBaseIntervalTicks < 0) { error = "The configured output interval cannot be negative."; return false; }

		const GearNode* anchor = first->y < second->y || (first->y == second->y && first->x <= second->x) ? first : second;
		const std::string newId = anchor->definitionId + ":t" + std::to_string(anchor->tier + 1) + "@" + std::to_string(anchor->x) + "," + std::to_string(anchor->y);
		for (const GearNode& node : nodes)
			if (node.id != first->id && node.id != second->id && node.id == newId)
			{
				error = "The merged gear ID is already installed.";
				return false;
			}

		GearNode replacement = *anchor;
		replacement.id = newId;
		replacement.tier = anchor->tier + 1;
		replacement.baseIntervalTicks = nextTierBaseIntervalTicks;
		const std::string firstId = first->id;
		const std::string secondId = second->id;
		nodes.erase(std::remove_if(nodes.begin(), nodes.end(),
			[&](const GearNode& node) { return node.id == firstId || node.id == secondId; }), nodes.end());
		nodes.push_back(replacement);
		merged = replacement;
		error.clear();
		return true;
	}

	GearNetworkResult RebuildNetwork(const GearBoard& board, int boosterEachPercent, int boosterCapPercent)
	{
		std::vector<const GearNode*> ordered;
		for (const GearNode& node : board.Nodes()) ordered.push_back(&node);
		std::stable_sort(ordered.begin(), ordered.end(), RowMajorLess);

		GearNetworkResult result;
		std::unordered_map<std::string, std::vector<const GearNode*>> adjacency;
		for (const GearNode* node : ordered) adjacency[node->id];
		for (const GearNode* node : ordered)
		{
			for (const NetworkStep& step : NetworkSteps)
			{
				const GearNode* neighbor = board.At(node->x + step.dx, node->y + step.dy);
				if (neighbor == nullptr || node->id.compare(neighbor->id) >= 0) continue;
				const auto reciprocal = static_cast<Direction>((static_cast<int>(step.direction) + 2) % 4);
				if (!node->HasPort(step.direction) || !neighbor->HasPort(reciprocal)) continue;
				adjacency[node->id].push_back(neighbor);
				adjacency[neighbor->id].push_back(node);
				result.edges.emplace_back(node->id, neighbor->id);
			}
		}

		for (const GearNode* node : ordered)
		{
			GearNodeResult& entry = result.nodes[node->id];
			entry.id = node->id;
		}

		std::unordered_set<std::string> visited;
		for (const GearNode* root : ordered)
		{
			if (!visited.insert(root->id).second) continue;
			std::vector<const GearNode*> component;
			std::unordered_map<std::string, int> parity{ { root->id, 0 } };
			std::deque<const GearNode*> queue{ root };
			bool oddLoop = false;
			while (!queue.empty())
			{
				const GearNode* current = queue.front();
				queue.pop_front();
				component.push_back(current);
				for (const GearNode* neighbor : adjacency[current->id])
				{
					const int expected = 1 - parity[current->id];
					const auto known = parity.find(neighbor->id);
					if (known == parity.end())
					{
						parity[neighbor->id] = expected;
						visited.insert(neighbor->id);
						queue.push_back(neighbor);
					}
					else if (known->second != expected) oddLoop = true;
				}
			}

			const auto cores = std::count_if(component.begin(), component.end(), [](const GearNode* n) { return n->kind == GearKind::Core; });
			const NetworkState state = cores == 0 ? NetworkState::Unpowered
				: cores > 1 ? NetworkState::Conflicted
				: oddLoop ? NetworkState::Jammed : NetworkState::Powered;
			const auto boosters = static_cast<int>(std::count_if(component.begin(), component.end(), [](const GearNode* n) { return n->kind == GearKind::Booster; }));
			const int bonus = std::min(boosterCapPercent, boosters * boosterEachPercent);
			for (const GearNode* node : component)
			{
				const bool poweredOutput = node->kind == GearKind::Output && state == NetworkState::Powered;
				const int nodeBonus = poweredOutput ? bonus : 0;
				const int interval = poweredOutput && node->baseIntervalTicks > 0
					? std::max(1, (node->baseIntervalTicks * 100 + (100 + nodeBonus) - 1) / (100 + nodeBonus))
					: 0;
				GearNodeResult& entry = result.nodes[node->id];
				entry.state = state;
				entry.rotationParity = parity[node->id];
				entry.boosterBonusPercent = nodeBonus;
				entry.effectiveIntervalTicks = interval;
			}
		}
		return result;
	}
}
