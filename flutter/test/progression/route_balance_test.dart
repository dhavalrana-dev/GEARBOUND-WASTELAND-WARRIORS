// Route pressure (GB-051, task 7.4): every route node is a three-wave mission
// whose difficulty the route pressure probe measures. These tests pin the
// properties the waves were tuned for, so a change to waves, enemies or combat
// rules that breaks them fails here, not in playtests.
import 'dart:io';

import 'package:flutter_test/flutter_test.dart';

import '../../tool/route_pressure.dart';

void main() {
  final probe = RouteProbe();
  final results = {
    for (final id in probe.nodeIds)
      id: {
        for (final build in builds.entries)
          build.key: probe.spread(probe.wavesFor(id), build.value),
      },
  };

  test('every route node is a three-wave mission', () {
    for (final id in probe.nodeIds) {
      expect(probe.wavesFor(id), hasLength(3), reason: id);
    }
  });

  test('the starter board alone never clears a node', () {
    for (final id in probe.nodeIds) {
      expect(results[id]!['starter']!.best, 0, reason: id);
    }
  });

  test('the invested build is affordable and earns at least 2 stars', () {
    for (final id in probe.nodeIds) {
      final invested = results[id]!['invested']!;
      expect(invested.affordable, isTrue, reason: id);
      expect(invested.median, greaterThanOrEqualTo(2), reason: id);
      expect(invested.worst, greaterThanOrEqualTo(1), reason: id);
    }
  });

  test('after the first node, investing beats the minimum build', () {
    for (final id in probe.nodeIds.skip(1)) {
      expect(
        results[id]!['invested']!.median,
        greaterThan(results[id]!['minimum']!.median),
        reason: id,
      );
    }
  });

  test('the minimum build stops being enough by the Sunken region', () {
    for (final id in probe.nodeIds.where((id) => id.startsWith('sunken'))) {
      expect(results[id]!['minimum']!.median, 0, reason: id);
    }
  });

  test('docs/ROUTE_PRESSURE.md is current', () {
    expect(report(probe), File(reportPath).readAsStringSync());
  });
}
