// ignore_for_file: avoid_print

/// Generates or checks shared/test-fixtures/projection_cases.json: golden lane
/// projection results from shared/art/projection.json. The Unreal C++ port
/// (unreal/Source/GearboundCore, ProjectionCases check) recomputes every case
/// and must match exactly; all values are integers.
///
///   dart run tool/projection_cases.dart          # rewrite the fixture
///   dart run tool/projection_cases.dart --check  # fail if it is stale
library;

import 'dart:convert';
import 'dart:io';

import 'package:gearbound/presentation/lane_projection.dart';

const projectionPath = '../shared/art/projection.json';
const fixturePath = '../shared/test-fixtures/projection_cases.json';

/// (lane, positionMm, worldLengthMm, elevation) inputs. The invalid ones (an
/// unknown lane, a non-positive world length, a negative elevation) must
/// project to null in every engine.
List<(int, int, int, int)> pointInputs() {
  final inputs = <(int, int, int, int)>[];
  for (var lane = 0; lane < 3; lane++) {
    for (final position in [
      -500,
      0,
      1,
      2500,
      3333,
      5000,
      6667,
      9999,
      10000,
      12000,
    ]) {
      inputs.add((lane, position, 10000, 0));
    }
    for (final position in [0, 1234, 7299, 7300]) {
      for (final elevation in [0, 1, 333, 1250]) {
        inputs.add((lane, position, 7300, elevation));
      }
    }
  }
  inputs.addAll([
    (3, 100, 10000, 0),
    (-1, 100, 10000, 0),
    (1, 100, 0, 0),
    (1, 100, -5, 0),
    (2, 100, 10000, -1),
  ]);
  return inputs;
}

/// A mixed battlefield: shadows, bodies, attached effects, shots and hit
/// effects across all lanes, listed out of order on purpose.
const sceneItems = <(int, int, RenderRole, int)>[
  // (entityId, lane, role, positionMm)
  (7, 2, RenderRole.body, 4200),
  (3, 0, RenderRole.body, 8100),
  (7, 2, RenderRole.shadow, 4200),
  (12, 1, RenderRole.projectile, 3000),
  (3, 0, RenderRole.shadow, 8100),
  (1, 1, RenderRole.body, 900),
  (9, 2, RenderRole.effect, 4300),
  (1, 1, RenderRole.attachedVfx, 900),
  (2, 1, RenderRole.body, 900),
  (4, 0, RenderRole.body, 7000),
  (7, 2, RenderRole.attachedVfx, 4200),
  (5, 2, RenderRole.body, 4200),
];

void main(List<String> args) {
  final projection = LaneProjection.fromJson(
    jsonDecode(File(projectionPath).readAsStringSync()) as Map<String, Object?>,
  );

  final points = [
    for (final (lane, position, world, elevation) in pointInputs())
      {
        'lane': lane,
        'positionMm': position,
        'worldLengthMm': world,
        'elevation': elevation,
        'expected': projection
            .project(
              lane: lane,
              positionMm: position,
              worldLengthMm: world,
              elevation: elevation,
            )
            ?.toJson(),
      },
  ];

  final sizes = [
    for (var lane = 0; lane < 3; lane++)
      for (final size in [0, 1, 96, 1467, 10000])
        {'lane': lane, 'size': size, 'expected': projection.scaled(lane, size)},
  ];

  final items = <Map<String, Object?>>[];
  for (final (entityId, lane, role, position) in sceneItems) {
    final point = projection.project(
      lane: lane,
      positionMm: position,
      worldLengthMm: 10000,
    )!;
    items.add({
      'entityId': entityId,
      'lane': lane,
      'role': role.name,
      'positionMm': position,
      'sortKey': projection.sortKey(
        lane: lane,
        groundY: point.groundY,
        role: role,
        entityId: entityId,
      ),
    });
  }
  final order = [...items]
    ..sort((a, b) => (a['sortKey']! as int).compareTo(b['sortKey']! as int));

  final invalidSortKeys = [
    {'lane': 3, 'groundY': 0, 'role': 'body', 'entityId': 1},
    {'lane': 0, 'groundY': 0, 'role': 'body', 'entityId': -1},
    {
      'lane': 0,
      'groundY': 0,
      'role': 'body',
      'entityId': projection.entityStride,
    },
    {
      'lane': 0,
      'groundY': projection.laneStride,
      'role': 'body',
      'entityId': 1,
    },
  ];
  for (final input in invalidSortKeys) {
    final key = projection.sortKey(
      lane: input['lane']! as int,
      groundY: input['groundY']! as int,
      role: RenderRole.values.byName(input['role']! as String),
      entityId: input['entityId']! as int,
    );
    if (key != null) {
      throw StateError('invalid sort key input was accepted: $input');
    }
  }

  final fixture = {
    'schemaVersion': 1,
    'generatedBy': 'flutter/tool/projection_cases.dart',
    'projection': 'art/projection.json',
    'rules':
        'Integer math, division truncates toward zero. x = startX + (endX - startX) * '
        'clamp(positionMm, 0, worldLengthMm) / worldLengthMm; y = baselineY - elevation * '
        'scale / 10000; shadowX = x + shadow.offsetX * scale / 10000; shadowY = baselineY + '
        'shadow.offsetY * scale / 10000. expected is null for an unknown lane, a non-positive '
        'world length or a negative elevation. scaled = size * scale / 10000. sortKey follows '
        'projection.json sortKey.formula with groundY = the lane baseline; scene.order lists '
        'items back to front by ascending sortKey. invalidSortKeys must be rejected.',
    'points': points,
    'sizes': sizes,
    'scene': {
      'items': items,
      'order': [
        for (final item in order) '${item['role']}:${item['entityId']}',
      ],
    },
    'invalidSortKeys': invalidSortKeys,
  };

  final text = '${const JsonEncoder.withIndent('  ').convert(fixture)}\n';
  final file = File(fixturePath);
  if (args.contains('--check')) {
    if (!file.existsSync() || file.readAsStringSync() != text) {
      print(
        'projection_cases.json is stale; run dart run tool/projection_cases.dart',
      );
      exit(1);
    }
    print('projection cases up to date');
    return;
  }
  file.writeAsStringSync(text);
  print('wrote $fixturePath');
}
