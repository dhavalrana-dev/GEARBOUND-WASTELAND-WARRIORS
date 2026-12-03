#include "GearboundCore/Projection.h"

#include "GearboundCore/SharedJson.h"

#include <algorithm>

namespace gearbound::core
{
	namespace
	{
		constexpr const char* RoleNames[] = { "shadow", "body", "attachedVfx", "projectile", "effect" };
	}

	const char* RenderRoleName(RenderRole role) { return RoleNames[static_cast<int>(role)]; }

	bool ParseRenderRole(std::string_view name, RenderRole& role)
	{
		for (int i = 0; i < 5; ++i)
		{
			if (name == RoleNames[i])
			{
				role = static_cast<RenderRole>(i);
				return true;
			}
		}
		return false;
	}

	bool LaneProjection::Load(std::string_view json, LaneProjection& out, std::string& error)
	{
		JsonValue root;
		if (!ParseJson(json, root, error)) return false;
		JsonReader reader;
		const JsonValue& doc = reader.Obj(root, "projection.json");
		if (reader.Ok() && (reader.Int(doc, "schemaVersion") != 1 || reader.Int(doc, "denominator") != Denominator))
			reader.Fail("projection.json: unsupported schemaVersion or denominator");

		LaneProjection result;
		for (const JsonValue& item : reader.Arr(doc, "lanes"))
		{
			ProjectionLane lane;
			lane.lane = reader.Int(item, "lane");
			lane.baselineY = reader.Int(item, "baselineY");
			lane.startX = reader.Int(item, "startX");
			lane.endX = reader.Int(item, "endX");
			lane.scale = reader.Int(item, "scale");
			if (reader.Ok() && lane.lane != static_cast<int>(result.lanes.size())) reader.Fail("projection.json: lanes must be in order from 0");
			result.lanes.push_back(lane);
		}
		if (reader.Ok() && result.lanes.empty()) reader.Fail("projection.json: no lanes");

		const JsonValue& shadow = reader.Obj(doc, "shadow", "projection.json shadow");
		result.shadowOffsetX = reader.Int(shadow, "offsetX");
		result.shadowOffsetY = reader.Int(shadow, "offsetY");
		const JsonValue& priorities = reader.Obj(doc, "renderPriorities", "projection.json renderPriorities");
		for (int i = 0; i < 5; ++i) result.priorities[i] = reader.Int(priorities, RoleNames[i]);
		const JsonValue& sortKey = reader.Obj(doc, "sortKey", "projection.json sortKey");
		result.laneStride = reader.Long(sortKey, "laneStride");
		result.priorityStride = reader.Long(sortKey, "priorityStride");
		result.entityStride = reader.Long(sortKey, "entityStride");
		if (reader.Ok())
		{
			const bool prioritiesFit = std::all_of(std::begin(result.priorities), std::end(result.priorities),
				[&](int p) { return p >= 0 && p < result.priorityStride; });
			if (!prioritiesFit || result.laneStride <= Denominator || result.entityStride < 1)
				reader.Fail("projection.json: sort strides are too small");
		}
		if (!reader.Ok())
		{
			error = reader.Error();
			return false;
		}
		out = std::move(result);
		return true;
	}

	std::optional<ProjectedPoint> LaneProjection::Project(int lane, int64_t positionMm, int64_t worldLengthMm, int elevation) const
	{
		if (lane < 0 || lane >= LaneCount() || worldLengthMm <= 0 || elevation < 0) return std::nullopt;
		const ProjectionLane& strip = Lane(lane);
		const int64_t clamped = std::clamp<int64_t>(positionMm, 0, worldLengthMm);
		ProjectedPoint point;
		point.x = static_cast<int>(strip.startX + int64_t(strip.endX - strip.startX) * clamped / worldLengthMm);
		point.y = static_cast<int>(strip.baselineY - int64_t(elevation) * strip.scale / Denominator);
		point.groundY = strip.baselineY;
		point.scale = strip.scale;
		point.shadowX = static_cast<int>(point.x + int64_t(shadowOffsetX) * strip.scale / Denominator);
		point.shadowY = static_cast<int>(strip.baselineY + int64_t(shadowOffsetY) * strip.scale / Denominator);
		return point;
	}

	int64_t LaneProjection::Scaled(int lane, int64_t size) const { return size * Lane(lane).scale / Denominator; }

	std::optional<int64_t> LaneProjection::SortKey(int lane, int groundY, RenderRole role, int64_t entityId) const
	{
		if (lane < 0 || lane >= LaneCount() || groundY < 0 || groundY >= laneStride || entityId < 0 || entityId >= entityStride)
			return std::nullopt;
		return ((lane * laneStride + groundY) * priorityStride + priorities[static_cast<int>(role)]) * entityStride + entityId;
	}
}
