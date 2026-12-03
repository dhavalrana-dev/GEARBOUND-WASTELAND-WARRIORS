// ignore_for_file: avoid_print

/// Generates or checks shared/test-fixtures/progression_cases.json: scripted
/// campaign progress sessions (Supply Log, star chests, first clears, Overclock
/// Streak, daily and weekly contracts, the Scrapstorm event, weekly rule sets,
/// achievements, booster use and the rollback-safe clock). The Unreal C++ port
/// (unreal/Source/GearboundCore, ProgressionCases check) replays them.
///
///   dart run tool/progression_cases.dart          # rewrite the fixture
///   dart run tool/progression_cases.dart --check  # fail if it is stale
///
/// Expected values come from CampaignProgress with the contract rules in
/// shared/events/progression_rewards.json. Every time is UTC, so day and week
/// keys follow UTC dates.
library;

import 'dart:convert';
import 'dart:io';

import 'package:gearbound/progression/campaign_progress.dart';
import 'package:gearbound/progression/rewards.dart';

const fixturePath = '../shared/test-fixtures/progression_cases.json';

/// Ops (each with an optional `at`, a UTC ISO-8601 time):
/// claimLogin, canClaimLogin, claimStarChest(stars), victory(level, stars,
/// powered?, vanguard?, merges?), defeat, abandon, setup(powered), laneCommand,
/// claimEventTier(points), claimWeeklyChest, consumeBooster(id, attempt?),
/// daily, weekly, weeklyRule, refresh, and save (toJson, a text round trip,
/// then continue on CampaignProgress.fromJson of that JSON; the step records
/// the saved JSON).
final scripts = <Map<String, Object?>>[
  {
    'id': 'supply-log-and-clock-rollback',
    'ops': [
      {'op': 'canClaimLogin', 'at': '2026-11-23T10:00:00.000Z'},
      {'op': 'claimLogin', 'at': '2026-11-23T10:00:00.000Z'},
      {'op': 'claimLogin', 'at': '2026-11-23T23:59:59.000Z'},
      {'op': 'canClaimLogin', 'at': '2026-11-24T00:00:00.000Z'},
      {'op': 'claimLogin', 'at': '2026-11-24T08:30:00.000Z'},
      {'op': 'claimLogin', 'at': '2026-11-20T09:00:00.000Z'},
      {'op': 'canClaimLogin', 'at': '2026-11-21T09:00:00.000Z'},
      {'op': 'claimLogin', 'at': '2026-11-26T07:00:00.000Z'},
      {'op': 'save'},
      {'op': 'claimLogin', 'at': '2026-11-27T07:00:00.000Z'},
      {'op': 'claimLogin', 'at': '2026-11-28T07:00:00.000Z'},
      {'op': 'claimLogin', 'at': '2026-11-29T07:00:00.000Z'},
      {'op': 'claimLogin', 'at': '2026-11-30T07:00:00.000Z'},
      {'op': 'claimLogin', 'at': '2026-12-01T07:00:00.000Z'},
      {'op': 'claimLogin', 'at': '2026-12-02T07:00:00.000Z'},
    ],
  },
  {
    'id': 'clears-chests-streak-and-events',
    'ops': [
      {
        'op': 'victory',
        'level': 'copperwash-03',
        'stars': 3,
        'at': '2026-11-23T12:00:00.000Z',
      },
      {
        'op': 'victory',
        'level': 'copperwash-01',
        'stars': 4,
        'at': '2026-11-23T12:00:00.000Z',
      },
      {
        'op': 'victory',
        'level': 'copperwash-99',
        'stars': 1,
        'at': '2026-11-23T12:00:00.000Z',
      },
      {
        'op': 'victory',
        'level': 'copperwash-01',
        'stars': 2,
        'powered': 4,
        'at': '2026-11-23T12:00:00.000Z',
      },
      {
        'op': 'victory',
        'level': 'copperwash-01',
        'stars': 3,
        'merges': 2,
        'at': '2026-11-23T12:05:00.000Z',
      },
      {
        'op': 'victory',
        'level': 'copperwash-01',
        'stars': 1,
        'at': '2026-11-23T12:10:00.000Z',
      },
      {
        'op': 'victory',
        'level': 'copperwash-02',
        'stars': 3,
        'vanguard': true,
        'at': '2026-11-23T12:20:00.000Z',
      },
      {'op': 'defeat'},
      {
        'op': 'victory',
        'level': 'copperwash-03',
        'stars': 3,
        'merges': 3,
        'at': '2026-11-23T12:30:00.000Z',
      },
      {'op': 'abandon'},
      {
        'op': 'victory',
        'level': 'copperwash-04',
        'stars': 2,
        'powered': 5,
        'at': '2026-11-23T12:40:00.000Z',
      },
      {'op': 'claimStarChest', 'stars': 12, 'at': '2026-11-23T12:41:00.000Z'},
      {
        'op': 'victory',
        'level': 'copperwash-05',
        'stars': 3,
        'at': '2026-11-23T12:50:00.000Z',
      },
      {'op': 'claimStarChest', 'stars': 6, 'at': '2026-11-23T12:51:00.000Z'},
      {'op': 'claimStarChest', 'stars': 12, 'at': '2026-11-23T12:51:00.000Z'},
      {'op': 'claimStarChest', 'stars': 12, 'at': '2026-11-23T12:52:00.000Z'},
      {'op': 'claimStarChest', 'stars': 7, 'at': '2026-11-23T12:52:00.000Z'},
      {'op': 'claimStarChest', 'stars': 18, 'at': '2026-11-23T12:52:00.000Z'},
      {'op': 'claimEventTier', 'points': 3, 'at': '2026-11-23T13:00:00.000Z'},
      {'op': 'claimEventTier', 'points': 3, 'at': '2026-11-23T13:00:00.000Z'},
      {'op': 'claimEventTier', 'points': 4, 'at': '2026-11-23T13:00:00.000Z'},
      {'op': 'claimEventTier', 'points': 6, 'at': '2026-11-23T13:00:00.000Z'},
      {'op': 'claimEventTier', 'points': 10, 'at': '2026-11-23T13:00:00.000Z'},
      {
        'op': 'consumeBooster',
        'id': 'booster.vanguard',
        'attempt': 'attempt-1',
        'at': '2026-11-23T13:10:00.000Z',
      },
      {
        'op': 'consumeBooster',
        'id': 'booster.vanguard',
        'attempt': 'attempt-1',
        'at': '2026-11-23T13:10:00.000Z',
      },
      {
        'op': 'consumeBooster',
        'id': 'booster.vanguard',
        'at': '2026-11-23T13:11:00.000Z',
      },
      {
        'op': 'consumeBooster',
        'id': 'booster.vanguard',
        'attempt': 'attempt-2',
        'at': '2026-11-23T13:12:00.000Z',
      },
      {
        'op': 'consumeBooster',
        'id': 'booster.vanguard',
        'attempt': 'attempt-3',
        'at': '2026-11-23T13:13:00.000Z',
      },
      {'op': 'save'},
      {
        'op': 'victory',
        'level': 'ironwood-01',
        'stars': 1,
        'at': '2026-11-30T09:00:00.000Z',
      },
      {'op': 'claimEventTier', 'points': 3, 'at': '2026-11-30T09:01:00.000Z'},
      {
        'op': 'victory',
        'level': 'copperwash-01',
        'stars': 2,
        'at': '2026-11-30T09:10:00.000Z',
      },
      {'op': 'claimEventTier', 'points': 3, 'at': '2026-11-30T09:11:00.000Z'},
    ],
  },
  {
    'id': 'contracts-and-weekly-chest',
    'ops': [
      {'op': 'daily', 'at': '2026-11-23T08:00:00.000Z'},
      {'op': 'weekly', 'at': '2026-11-23T08:00:00.000Z'},
      {'op': 'weeklyRule', 'at': '2026-11-23T08:00:00.000Z'},
      {'op': 'setup', 'powered': 2, 'at': '2026-11-23T08:05:00.000Z'},
      {'op': 'setup', 'powered': 1, 'at': '2026-11-23T08:06:00.000Z'},
      {'op': 'setup', 'powered': 6, 'at': '2026-11-23T08:07:00.000Z'},
      {'op': 'laneCommand', 'at': '2026-11-23T08:10:00.000Z'},
      {'op': 'laneCommand', 'at': '2026-11-23T08:11:00.000Z'},
      {'op': 'laneCommand', 'at': '2026-11-23T08:12:00.000Z'},
      {
        'op': 'victory',
        'level': 'copperwash-01',
        'stars': 3,
        'powered': 4,
        'at': '2026-11-23T08:20:00.000Z',
      },
      {'op': 'claimWeeklyChest', 'at': '2026-11-23T08:21:00.000Z'},
      {'op': 'daily', 'at': '2026-11-24T08:00:00.000Z'},
      {
        'op': 'victory',
        'level': 'copperwash-02',
        'stars': 2,
        'at': '2026-11-24T08:20:00.000Z',
      },
      {'op': 'laneCommand', 'at': '2026-11-24T08:21:00.000Z'},
      {'op': 'laneCommand', 'at': '2026-11-24T08:22:00.000Z'},
      {'op': 'laneCommand', 'at': '2026-11-24T08:23:00.000Z'},
      {'op': 'save'},
      {
        'op': 'victory',
        'level': 'copperwash-03',
        'stars': 1,
        'at': '2026-11-25T08:20:00.000Z',
      },
      {'op': 'laneCommand', 'at': '2026-11-25T08:21:00.000Z'},
      {'op': 'laneCommand', 'at': '2026-11-25T08:22:00.000Z'},
      {'op': 'laneCommand', 'at': '2026-11-25T08:23:00.000Z'},
      {
        'op': 'victory',
        'level': 'copperwash-04',
        'stars': 1,
        'at': '2026-11-26T08:20:00.000Z',
      },
      {'op': 'claimWeeklyChest', 'at': '2026-11-26T08:21:00.000Z'},
      {'op': 'claimWeeklyChest', 'at': '2026-11-26T08:22:00.000Z'},
      {'op': 'weekly', 'at': '2026-11-30T08:00:00.000Z'},
      {'op': 'weeklyRule', 'at': '2026-11-30T08:00:00.000Z'},
      {'op': 'refresh', 'at': '2026-12-07T08:00:00.000Z'},
      {'op': 'weeklyRule', 'at': '2026-12-07T08:00:00.000Z'},
    ],
  },
];

/// Contract and weekly-rule selection vectors: [ProgressionContractRules]
/// dailyFor/weeklyFor by unlocked level and period key, and weeklyRuleFor by
/// week key (including a malformed key and weeks before the 2026-01-05 epoch).
Map<String, Object?> _selections(ProgressionContractRules rules) => {
  'contracts': [
    for (final unlocked in [0, 4, 11])
      for (final key in [
        '2026-11-23',
        '2026-11-24',
        '2026-12-31',
        '2027-01-01',
      ])
        {
          'unlockedLevelIndex': unlocked,
          'periodKey': key,
          'daily': [for (final c in rules.dailyFor(unlocked, key)) c.id],
          'weekly': [for (final c in rules.weeklyFor(unlocked, key)) c.id],
        },
  ],
  'weeklyRules': [
    for (final key in [
      '2026-01-05',
      '2026-01-12',
      '2025-12-29',
      '2025-12-22',
      '2026-11-23',
      '2026-11-30',
      'not-a-date',
      '',
    ])
      {'weekKey': key, 'rule': rules.weeklyRuleFor(key)?.id},
  ],
};

Map<String, Object?> _snapshot(CampaignProgress p, Object? result) => {
  'result': result,
  'scrap': p.scrap,
  'boosters': p.boosters,
  'winStreak': p.winStreak,
  'loginStep': p.loginStep,
  'totalStars': p.totalStars,
  'unlockedLevelIndex': p.unlockedLevelIndex,
  'eventPoints': p.eventPoints,
  'dayKey': p.dayKey,
  'weekKey': p.weekKey,
  'clockRollbackDetected': p.clockRollbackDetected,
};

({List<Map<String, Object?>> steps, CampaignProgress progress}) run(
  Map<String, Object?> script,
  ProgressionContractRules rules,
) {
  var p = CampaignProgress();
  final steps = <Map<String, Object?>>[];
  for (final op in (script['ops'] as List).cast<Map<String, Object?>>()) {
    final at = op['at'] == null ? null : DateTime.parse(op['at'] as String);
    Object? result;
    Object? saved;
    switch (op['op']) {
      case 'claimLogin':
        result = p.claimLogin(at: at);
      case 'canClaimLogin':
        result = p.canClaimLogin(at: at);
      case 'claimStarChest':
        result = p.claimStarChest(op['stars'] as int, at: at);
      case 'victory':
        result = p.recordVictory(
          op['level'] as String,
          op['stars'] as int,
          at: at,
          rules: rules,
          poweredGearCount: op['powered'] as int? ?? 0,
          usedVanguard: op['vanguard'] as bool? ?? false,
          mergeCount: op['merges'] as int? ?? 0,
        );
      case 'defeat':
        p.recordDefeat();
        result = null;
      case 'abandon':
        p.recordAbandon();
        result = null;
      case 'setup':
        p.recordSetup(op['powered'] as int, at: at, rules: rules);
        result = null;
      case 'laneCommand':
        p.recordLaneCommand(at: at, rules: rules);
        result = null;
      case 'claimEventTier':
        result = p.claimEventTier(op['points'] as int, at: at);
      case 'claimWeeklyChest':
        result = p.claimWeeklyCompletionChest(at: at, rules: rules);
      case 'consumeBooster':
        result = p.consumeBooster(
          op['id'] as String,
          attemptKey: op['attempt'] as String?,
          at: at,
        );
      case 'daily':
        result = [for (final c in p.dailyContractsFor(rules, at: at)) c.id];
      case 'weekly':
        result = [for (final c in p.weeklyContractsFor(rules, at: at)) c.id];
      case 'weeklyRule':
        result = p.weeklyRuleFor(rules, at: at)?.id;
      case 'refresh':
        p.refreshPeriods(at: at);
        result = null;
      case 'save':
        // Round-trip through text, as the campaign store does.
        saved = jsonDecode(p.encode());
        p = CampaignProgress.fromJson(saved as Map<String, Object?>);
        result = 'saved';
      default:
        throw ArgumentError('unknown op ${op['op']}');
    }
    steps.add({..._snapshot(p, result), 'save': ?saved});
  }
  return (steps: steps, progress: p);
}

Map<String, Object?> build() {
  final rules = ProgressionContractRules.fromJson(
    jsonDecode(
      File('../shared/events/progression_rewards.json').readAsStringSync(),
    ) as Map<String, Object?>,
  );
  // The C++ port takes a level's chapter from its id prefix (the text before
  // the last '-'); fail here if the Dart campaign ever stops matching that.
  for (final level in campaignLevels) {
    final prefix = level.id.substring(0, level.id.lastIndexOf('-'));
    final sameChapter = campaignLevels
        .where((other) => other.id.startsWith('$prefix-'))
        .every((other) => other.chapter == level.chapter);
    if (!sameChapter) {
      throw StateError('chapter prefix rule breaks at ${level.id}');
    }
  }
  final cases = <Map<String, Object?>>[];
  for (final script in scripts) {
    final replay = run(script, rules);
    cases.add({
      'id': script['id'],
      'ops': script['ops'],
      'steps': replay.steps,
      'final': jsonDecode(replay.progress.encode()),
    });
  }
  return {
    'schemaVersion': 1,
    'generatedBy': 'flutter/tool/progression_cases.dart',
    'rules':
        'Replay ops on a fresh CampaignProgress with the contract rules in '
        'shared/events/progression_rewards.json. steps[i] is the state after '
        'ops[i]; result is the op return value (bool, contract ids, a rule id, '
        'or null). A save step also holds the saved JSON, and play continues '
        'from that JSON. final is the save JSON after the last op. Times are '
        'UTC; campaign levels and chapters follow shared/missions/'
        'campaign_route.json ids, chapter = id up to the last "-".',
    'campaignLevels': [for (final level in campaignLevels) level.id],
    'selections': _selections(rules),
    'cases': cases,
  };
}

void main(List<String> args) {
  final text = '${const JsonEncoder.withIndent('  ').convert(build())}\n';
  final file = File(fixturePath);
  if (args.contains('--check')) {
    if (!file.existsSync() || file.readAsStringSync() != text) {
      print(
        'progression_cases.json is stale; run dart run tool/progression_cases.dart',
      );
      exit(1);
    }
    print('progression cases up to date');
    return;
  }
  file.writeAsStringSync(text);
  print('wrote $fixturePath');
}
