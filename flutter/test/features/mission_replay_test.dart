import 'dart:convert';
import 'dart:io';

import 'package:flutter_test/flutter_test.dart';
import 'package:gearbound/data/shared_rules.dart';

import '../../tool/mission_replay_cases.dart' as replay;

void main() {
  test('mission_replay_cases.json is what the Dart mission glue produces', () {
    // The generator replays every case through WorkshopController and
    // BattleSession; the Unreal core replays the same file (MissionReplay).
    expect(
      replay.generate(),
      File('../shared/test-fixtures/mission_replay_cases.json')
          .readAsStringSync(),
    );
  });

  test('the fixture covers wins and losses over several waves', () {
    final fixture = jsonDecode(
      File('../shared/test-fixtures/mission_replay_cases.json')
          .readAsStringSync(),
    ) as Map<String, Object?>;
    final results = [
      for (final c in (fixture['cases'] as List).cast<Map<String, Object?>>())
        (c['result'] as Map<String, Object?>)['phase'],
    ];
    expect(results, containsAll(['victory', 'defeat']));
  });

  test('route wave IDs', () {
    expect(routeWaveId('copperwash-01', 0), 'wave-copperwash-01');
    expect(routeWaveId('copperwash-01', 2), 'wave-copperwash-01-3');
  });
}
