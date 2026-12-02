import 'dart:ui' show FrameTiming, FramePhase;

import 'package:flutter/material.dart';
import 'package:flutter/scheduler.dart';
import 'package:flutter/services.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:gearbound/app/gearbound_app.dart';
import 'package:integration_test/integration_test.dart';

/// ART-B device reading (task 4.12): drives the profile-only ART-B review into
/// the isolated live mission, keeps combat running in portrait and then
/// landscape, and reports frame timings for the whole interval.
///
/// The review route uses an isolated in-memory save, so this never touches the
/// player's campaign progress. Taps go through the Flutter framework, not OS
/// input injection, which some phones block over ADB.
///
///   flutter drive --profile -d DEVICE_ID \
///     --driver test_driver/artb_benchmark_driver.dart \
///     --target integration_test/artb_device_benchmark_test.dart \
///     --dart-define=ARTB_SUSTAIN_SECONDS=600
///
/// The test prints `ARTB_MARK <name>` lines and then holds the scene for
/// [_holdForCapture], so a host script watching logcat can take screenshots.
const _sustainSeconds = int.fromEnvironment(
  'ARTB_SUSTAIN_SECONDS',
  defaultValue: 600,
);
const _holdForCapture = Duration(seconds: 6);

/// Frame timings from the engine, tagged with the review phase they belong to.
class _FrameLog {
  final frames = <(String, FrameTiming)>[];
  String phase = 'setup';

  void call(List<FrameTiming> timings) {
    for (final t in timings) {
      frames.add((phase, t));
    }
  }

  Map<String, dynamic> summarize(String phase) {
    final list = [
      for (final (p, t) in frames)
        if (phase == 'all' ? p != 'setup' : p == phase) t,
    ];
    if (list.length < 2) return {'frame_count': list.length};
    int us(Duration d) => d.inMicroseconds;
    final starts = [
      for (final t in list) t.timestampInMicroseconds(FramePhase.vsyncStart),
    ];
    final intervals = [
      for (var i = 1; i < starts.length; i++) starts[i] - starts[i - 1],
    ]..sort();
    final wallUs = starts.last - starts.first;
    final worst = intervals.sublist(
      intervals.length - (intervals.length ~/ 100).clamp(1, intervals.length),
    );
    final worstMeanUs = worst.reduce((a, b) => a + b) / worst.length;
    final build = [for (final t in list) us(t.buildDuration)]..sort();
    final raster = [for (final t in list) us(t.rasterDuration)]..sort();
    final total = [for (final t in list) us(t.totalSpan)]..sort();
    double pct(List<int> v, double q) => v[((v.length - 1) * q).round()] / 1000;
    double mean(List<int> v) => v.reduce((a, b) => a + b) / v.length / 1000;
    return {
      'frame_count': list.length,
      'wall_seconds': wallUs / 1e6,
      'average_fps': (list.length - 1) / (wallUs / 1e6),
      'one_percent_low_fps': 1e6 / worstMeanUs,
      'frame_interval_p50_ms': pct(intervals, 0.5),
      'frame_interval_p99_ms': pct(intervals, 0.99),
      'build_avg_ms': mean(build),
      'build_p99_ms': pct(build, 0.99),
      'raster_avg_ms': mean(raster),
      'raster_p90_ms': pct(raster, 0.9),
      'raster_p99_ms': pct(raster, 0.99),
      'raster_worst_ms': raster.last / 1000,
      'total_span_p99_ms': pct(total, 0.99),
      'frames_over_8_3ms_total_span': total.where((v) => v > 8333).length,
      'frames_over_16_7ms_total_span': total.where((v) => v > 16667).length,
    };
  }
}

void main() {
  final binding = IntegrationTestWidgetsFlutterBinding.ensureInitialized();
  // Let the Flame game loop draw every frame, as it would for a player.
  binding.framePolicy = LiveTestWidgetsFlutterBindingFramePolicy.fullyLive;

  Future<void> wait(WidgetTester tester, Duration duration) async {
    await Future<void>.delayed(duration);
    await tester.pump();
  }

  Future<void> waitFor(
    WidgetTester tester,
    Finder finder, {
    Duration timeout = const Duration(seconds: 20),
  }) async {
    final end = DateTime.now().add(timeout);
    while (finder.evaluate().isEmpty) {
      if (DateTime.now().isAfter(end)) {
        throw TestFailure('Timed out waiting for $finder');
      }
      await wait(tester, const Duration(milliseconds: 100));
    }
  }

  Future<void> tapText(WidgetTester tester, String text) async {
    final finder = find.text(text);
    await waitFor(tester, finder);
    await tester.ensureVisible(finder.first);
    await tester.pump();
    await tester.tap(finder.first, warnIfMissed: false);
    await wait(tester, const Duration(milliseconds: 600));
  }

  Future<void> mark(WidgetTester tester, String name) async {
    debugPrint('ARTB_MARK $name');
    await wait(tester, _holdForCapture);
  }

  Future<void> openLiveMission(WidgetTester tester) async {
    await tapText(tester, 'OPEN LIVE MISSION · ISOLATED SAVE');
    // The picker lists Copperwash missions by id; the last one is the
    // Scrapmaw boss mission used for the benchmark.
    final missions = find.textContaining('copperwash-');
    await waitFor(tester, missions);
    await tester.tap(missions.last, warnIfMissed: false);
    await waitFor(tester, find.text('START WAVE'));
    await wait(tester, const Duration(seconds: 1));
  }

  /// Starts the next wave when the workshop allows it, and reopens the mission
  /// after a victory or defeat so combat keeps running.
  Future<void> keepCombatRunning(WidgetTester tester) async {
    final back = find.text('BACK TO ROUTE');
    if (back.evaluate().isNotEmpty) {
      await tester.ensureVisible(back.first);
      await tester.tap(back.first, warnIfMissed: false);
      await wait(tester, const Duration(seconds: 1));
      await openLiveMission(tester);
    }
    final start = find.text('START WAVE');
    if (start.evaluate().isNotEmpty) {
      await tester.tap(start.first, warnIfMissed: false);
      await tester.pump();
    }
  }

  testWidgets('ART-B live mission holds up on a physical device', (
    tester,
  ) async {
    await SystemChrome.setPreferredOrientations([DeviceOrientation.portraitUp]);
    await tester.pumpWidget(const GearboundApp());
    await tapText(tester, 'ART-B REVIEW · CONCEPT ONLY');
    await openLiveMission(tester);
    await mark(tester, 'portrait-prep');

    final log = _FrameLog();
    SchedulerBinding.instance.addTimingsCallback(log.call);
    var cycles = 0;
    final sustainStart = DateTime.now();

    log.phase = 'portrait';
    await keepCombatRunning(tester);
    await wait(tester, const Duration(seconds: 4));
    await mark(tester, 'portrait-combat');

    log.phase = 'landscape';
    await SystemChrome.setPreferredOrientations([
      DeviceOrientation.landscapeLeft,
    ]);
    await wait(tester, const Duration(seconds: 2));
    await keepCombatRunning(tester);
    await wait(tester, const Duration(seconds: 2));
    await mark(tester, 'landscape-combat');

    final end = DateTime.now().add(const Duration(seconds: _sustainSeconds));
    while (DateTime.now().isBefore(end)) {
      final minute = DateTime.now().difference(sustainStart).inMinutes;
      log.phase = 'sustained-minute-${minute.toString().padLeft(2, '0')}';
      await keepCombatRunning(tester);
      await wait(tester, const Duration(seconds: 2));
      if (++cycles % 30 == 0) debugPrint('ARTB_PROGRESS ${cycles * 2}s');
    }
    await mark(tester, 'landscape-sustained-end');
    SchedulerBinding.instance.removeTimingsCallback(log.call);

    final phases = {for (final (p, _) in log.frames) p}..remove('setup');
    binding.reportData = {
      'artb_live_mission': {
        'sustain_seconds_requested': _sustainSeconds,
        'all': log.summarize('all'),
        for (final p in phases) p: log.summarize(p),
      },
    };
    debugPrint('ARTB_SUMMARY ${log.summarize('all')}');

    await SystemChrome.setPreferredOrientations(DeviceOrientation.values);
    expect(tester.takeException(), isNull);
  });
}
