/// Lane projection from shared/art/projection.json (RENDERING_ARCHITECTURE.md §3).
///
/// Every value is an integer: screen positions are 1/10000 of the battlefield
/// rectangle (x of its width, y of its height, from the top-left) and scales are
/// 1/10000. Integer division truncates toward zero, as in the Unreal C++ port
/// (`GearboundCore/Projection.h`) is planned but not implemented yet. The
/// shared fixture is the target for cross-engine parity. Visual scale never
/// changes gameplay: reach, range and hits stay in simulation mm.
library;

/// One lane strip of the battlefield ground.
class ProjectionLane {
  const ProjectionLane({
    required this.lane,
    required this.baselineY,
    required this.startX,
    required this.endX,
    required this.scale,
  });

  final int lane;
  final int baselineY;
  final int startX;
  final int endX;
  final int scale;
}

/// Where an entity lands on screen.
class ProjectedPoint {
  const ProjectedPoint({
    required this.x,
    required this.y,
    required this.groundY,
    required this.scale,
    required this.shadowX,
    required this.shadowY,
  });

  final int x;

  /// Drawn feet position, raised by the scaled elevation.
  final int y;

  /// The lane baseline under the entity; the sort key uses it.
  final int groundY;
  final int scale;
  final int shadowX;
  final int shadowY;

  Map<String, Object?> toJson() => {
    'x': x,
    'y': y,
    'groundY': groundY,
    'scale': scale,
    'shadowX': shadowX,
    'shadowY': shadowY,
  };
}

/// What an entity draws as, which sets its render priority inside a lane.
enum RenderRole { shadow, body, attachedVfx, projectile, effect }

class LaneProjection {
  LaneProjection._({
    required this.lanes,
    required this.shadowOffsetX,
    required this.shadowOffsetY,
    required this.priorities,
    required this.laneStride,
    required this.priorityStride,
    required this.entityStride,
  });

  static const int denominator = 10000;

  final List<ProjectionLane> lanes;
  final int shadowOffsetX;
  final int shadowOffsetY;
  final Map<RenderRole, int> priorities;
  final int laneStride;
  final int priorityStride;
  final int entityStride;

  /// Reads projection.json; throws [FormatException] when it does not hold.
  factory LaneProjection.fromJson(Map<String, Object?> json) {
    if (json['schemaVersion'] != 1 || json['denominator'] != denominator) {
      throw const FormatException(
        'projection.json: unsupported version or denominator',
      );
    }
    int read(Map<String, Object?> map, String key) {
      final value = map[key];
      if (value is! int)
        throw FormatException('projection.json: $key must be an integer');
      return value;
    }

    final lanes = <ProjectionLane>[];
    for (final item in json['lanes']! as List<Object?>) {
      final lane = item! as Map<String, Object?>;
      lanes.add(
        ProjectionLane(
          lane: read(lane, 'lane'),
          baselineY: read(lane, 'baselineY'),
          startX: read(lane, 'startX'),
          endX: read(lane, 'endX'),
          scale: read(lane, 'scale'),
        ),
      );
      if (lanes.last.lane != lanes.length - 1) {
        throw const FormatException(
          'projection.json: lanes must be in order from 0',
        );
      }
    }
    if (lanes.isEmpty) throw const FormatException('projection.json: no lanes');
    final shadow = json['shadow']! as Map<String, Object?>;
    final priorities = json['renderPriorities']! as Map<String, Object?>;
    final sortKey = json['sortKey']! as Map<String, Object?>;
    final projection = LaneProjection._(
      lanes: List.unmodifiable(lanes),
      shadowOffsetX: read(shadow, 'offsetX'),
      shadowOffsetY: read(shadow, 'offsetY'),
      priorities: {
        for (final role in RenderRole.values) role: read(priorities, role.name),
      },
      laneStride: read(sortKey, 'laneStride'),
      priorityStride: read(sortKey, 'priorityStride'),
      entityStride: read(sortKey, 'entityStride'),
    );
    if (projection.priorities.values.any(
          (p) => p < 0 || p >= projection.priorityStride,
        ) ||
        projection.laneStride <= denominator) {
      throw const FormatException(
        'projection.json: sort strides are too small',
      );
    }
    return projection;
  }

  /// Projects a simulation position, or returns null for an unknown lane, a
  /// non-positive world length or a negative elevation. Positions outside the
  /// world are clamped to its ends. [elevation] is in 1/10000 of the
  /// battlefield height before lane scaling.
  ProjectedPoint? project({
    required int lane,
    required int positionMm,
    required int worldLengthMm,
    int elevation = 0,
  }) {
    if (lane < 0 ||
        lane >= lanes.length ||
        worldLengthMm <= 0 ||
        elevation < 0) {
      return null;
    }
    final strip = lanes[lane];
    final clamped = positionMm.clamp(0, worldLengthMm);
    final x =
        strip.startX + (strip.endX - strip.startX) * clamped ~/ worldLengthMm;
    return ProjectedPoint(
      x: x,
      y: strip.baselineY - elevation * strip.scale ~/ denominator,
      groundY: strip.baselineY,
      scale: strip.scale,
      shadowX: x + shadowOffsetX * strip.scale ~/ denominator,
      shadowY: strip.baselineY + shadowOffsetY * strip.scale ~/ denominator,
    );
  }

  /// A size in battlefield units at this lane's scale.
  int scaled(int lane, int size) => size * lanes[lane].scale ~/ denominator;

  /// Back-to-front draw order: lane (far first), ground y, render role, then
  /// entity id, so equal keys never depend on list order. Returns null for an
  /// unknown lane or an entity id outside 0..entityStride-1.
  int? sortKey({
    required int lane,
    required int groundY,
    required RenderRole role,
    required int entityId,
  }) {
    if (lane < 0 ||
        lane >= lanes.length ||
        entityId < 0 ||
        entityId >= entityStride) {
      return null;
    }
    if (groundY < 0 || groundY >= laneStride) return null;
    return ((lane * laneStride + groundY) * priorityStride +
                priorities[role]!) *
            entityStride +
        entityId;
  }
}
