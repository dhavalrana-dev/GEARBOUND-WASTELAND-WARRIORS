// Lane projection from shared/art/projection.json (RENDERING_ARCHITECTURE.md §3), ported from
// flutter/lib/presentation/lane_projection.dart. Every value is an integer: screen positions are 1/10000 of
// the battlefield rectangle (x of its width, y of its height, from the top-left) and scales are 1/10000.
// Division truncates toward zero as in Dart, so shared/test-fixtures/projection_cases.json matches exactly.
// Visual scale never changes gameplay: reach, range and hits stay in simulation mm.
#pragma once

#include "GearboundCore/Export.h"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace gearbound::core
{
	struct GEARBOUNDCORE_API ProjectionLane
	{
		int lane = 0;
		int baselineY = 0;
		int startX = 0;
		int endX = 0;
		int scale = 0;
	};

	struct GEARBOUNDCORE_API ProjectedPoint
	{
		int x = 0;
		/// Drawn feet position, raised by the scaled elevation.
		int y = 0;
		/// The lane baseline under the entity; the sort key uses it.
		int groundY = 0;
		int scale = 0;
		int shadowX = 0;
		int shadowY = 0;
	};

	/// What an entity draws as, which sets its render priority inside a lane.
	enum class RenderRole { Shadow, Body, AttachedVfx, Projectile, Effect };

	/// The projection.json name of a role ("attachedVfx"), and back; false for an unknown name.
	GEARBOUNDCORE_API const char* RenderRoleName(RenderRole role);
	GEARBOUNDCORE_API bool ParseRenderRole(std::string_view name, RenderRole& role);

	class GEARBOUNDCORE_API LaneProjection
	{
	public:
		static constexpr int Denominator = 10000;

		/// Reads projection.json text; false with a message when it does not hold.
		static bool Load(std::string_view json, LaneProjection& out, std::string& error);

		/// Projects a simulation position, or nothing for an unknown lane, a non-positive world length or a
		/// negative elevation. Positions outside the world clamp to its ends. elevation is in 1/10000 of the
		/// battlefield height before lane scaling.
		std::optional<ProjectedPoint> Project(int lane, int64_t positionMm, int64_t worldLengthMm, int elevation = 0) const;

		/// A size in battlefield units at this lane's scale (lane must be valid).
		int64_t Scaled(int lane, int64_t size) const;

		/// Back-to-front draw order: lane (far first), ground y, render role, then entity id. Nothing for an
		/// unknown lane, a ground y outside 0..laneStride-1 or an entity id outside 0..entityStride-1.
		std::optional<int64_t> SortKey(int lane, int groundY, RenderRole role, int64_t entityId) const;

		int LaneCount() const { return static_cast<int>(lanes.size()); }
		const ProjectionLane& Lane(int lane) const { return lanes[static_cast<size_t>(lane)]; }

	private:
		std::vector<ProjectionLane> lanes;
		int shadowOffsetX = 0;
		int shadowOffsetY = 0;
		int priorities[5] = {};
		int64_t laneStride = 0;
		int64_t priorityStride = 0;
		int64_t entityStride = 0;
	};
}
