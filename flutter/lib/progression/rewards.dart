/// Earn-only reward tuning mirrored from shared/events/progression_rewards.json.
/// test/progression/rewards_parity_test.dart fails if the two drift apart.
library;

import 'dart:convert' show utf8;

import '../combat/combat_simulation.dart';

class BoosterDefinition {
  const BoosterDefinition({
    required this.id,
    required this.name,
    required this.description,
    required this.maxStack,
  });
  final String id;
  final String name;
  final String description;
  final int maxStack;
}

class RewardBundle {
  const RewardBundle({this.scrap = 0, this.boosters = const {}});
  final int scrap;
  final Map<String, int> boosters;
}

class StarChest {
  const StarChest({required this.stars, required this.reward});
  final int stars;
  final RewardBundle reward;
}

class ContractDefinition {
  const ContractDefinition({
    required this.id,
    required this.title,
    required this.target,
    required this.scrapReward,
    required this.eventType,
    this.availableFromLevelIndex = 0,
  });

  final String id;
  final String title;
  final int target;
  final int scrapReward;
  final String eventType;
  final int availableFromLevelIndex;

  factory ContractDefinition.fromJson(Map<String, Object?> json) =>
      ContractDefinition(
        id: json['id'] as String,
        title: json['title'] as String,
        target: json['target'] as int,
        scrapReward: json['scrapReward'] as int,
        eventType: json['eventType'] as String,
        availableFromLevelIndex: json['availableFromLevelIndex'] as int? ?? 0,
      );
}

class AchievementDefinition {
  const AchievementDefinition({
    required this.id,
    required this.title,
    required this.description,
    required this.eventType,
    required this.target,
    required this.cosmeticId,
    this.availableFromLevelIndex = 0,
  });

  final String id;
  final String title;
  final String description;
  final String eventType;
  final int target;
  final String cosmeticId;
  final int availableFromLevelIndex;

  factory AchievementDefinition.fromJson(Map<String, Object?> json) =>
      AchievementDefinition(
        id: json['id'] as String,
        title: json['title'] as String,
        description: json['description'] as String,
        eventType: json['eventType'] as String,
        target: json['target'] as int,
        cosmeticId: json['cosmeticId'] as String,
        availableFromLevelIndex: json['availableFromLevelIndex'] as int? ?? 0,
      );
}

class WeeklyRuleSetDefinition {
  const WeeklyRuleSetDefinition({
    required this.id,
    required this.title,
    required this.description,
    required this.effect,
    required this.bonusScrap,
    this.minimumPoweredGears = 0,
  });

  final String id;
  final String title;
  final String description;
  final String effect;
  final int bonusScrap;
  final int minimumPoweredGears;

  factory WeeklyRuleSetDefinition.fromJson(Map<String, Object?> json) =>
      WeeklyRuleSetDefinition(
        id: json['id'] as String,
        title: json['title'] as String,
        description: json['description'] as String,
        effect: json['effect'] as String,
        bonusScrap: json['bonusScrap'] as int,
        minimumPoweredGears: json['minimumPoweredGears'] as int? ?? 0,
      );
}

class ProgressionContractRules {
  const ProgressionContractRules({
    required this.dailyPool,
    required this.dailySelectionCount,
    required this.weeklyPool,
    required this.weeklySelectionCount,
    required this.weeklyCompletionChest,
    this.achievements = const [],
    this.weeklyRuleSets = const [],
  });

  final List<ContractDefinition> dailyPool;
  final int dailySelectionCount;
  final List<ContractDefinition> weeklyPool;
  final int weeklySelectionCount;
  final RewardBundle weeklyCompletionChest;
  final List<AchievementDefinition> achievements;
  final List<WeeklyRuleSetDefinition> weeklyRuleSets;

  List<ContractDefinition> dailyFor(int unlockedLevelIndex, String dayKey) =>
      _select(
        dailyPool,
        dailySelectionCount,
        unlockedLevelIndex,
        'daily:$dayKey',
      );

  List<ContractDefinition> weeklyFor(int unlockedLevelIndex, String weekKey) =>
      _select(
        weeklyPool,
        weeklySelectionCount,
        unlockedLevelIndex,
        'weekly:$weekKey',
      );

  WeeklyRuleSetDefinition? weeklyRuleFor(String weekKey) {
    if (weeklyRuleSets.isEmpty) return null;
    final ordered = [...weeklyRuleSets]..sort((a, b) => a.id.compareTo(b.id));
    final parsedMonday = DateTime.tryParse(weekKey);
    if (parsedMonday == null) return ordered.first;
    final monday = DateTime.utc(
      parsedMonday.year,
      parsedMonday.month,
      parsedMonday.day,
    );
    final epochMonday = DateTime.utc(2026, 1, 5);
    final weekIndex = monday.difference(epochMonday).inDays ~/ 7;
    final index =
        ((weekIndex % ordered.length) + ordered.length) % ordered.length;
    return ordered[index];
  }

  List<ContractDefinition> _select(
    List<ContractDefinition> pool,
    int count,
    int unlockedLevelIndex,
    String periodSeed,
  ) {
    final eligible =
        pool
            .where((task) => task.availableFromLevelIndex <= unlockedLevelIndex)
            .toList()
          ..sort((a, b) => a.id.compareTo(b.id));
    if (eligible.isEmpty || count <= 0) return const [];
    final selectedCount = count.clamp(1, eligible.length);
    var hash = 0x811c9dc5;
    for (final byte in utf8.encode(periodSeed)) {
      hash = ((hash ^ byte) * 0x01000193) & 0xffffffff;
    }
    final start = hash % eligible.length;
    return [
      for (var i = 0; i < selectedCount; i++)
        eligible[(start + i) % eligible.length],
    ];
  }

  factory ProgressionContractRules.fromJson(Map<String, Object?> json) {
    List<ContractDefinition> contracts(String key) => (json[key] as List)
        .map((value) {
          return ContractDefinition.fromJson(
            (value as Map).cast<String, Object?>(),
          );
        })
        .toList(growable: false);

    final chest = (json['weeklyCompletionChest'] as Map)
        .cast<String, Object?>();
    final boosters = (chest['boosters'] as Map).cast<String, Object?>();
    return ProgressionContractRules(
      dailyPool: contracts('dailyContracts'),
      dailySelectionCount: json['dailySelectionCount'] as int,
      weeklyPool: contracts('weeklyContracts'),
      weeklySelectionCount: json['weeklySelectionCount'] as int,
      weeklyCompletionChest: RewardBundle(
        scrap: chest['scrap'] as int,
        boosters: boosters.map((key, value) => MapEntry(key, value as int)),
      ),
      achievements: [
        for (final value in (json['achievements'] as List? ?? const []))
          AchievementDefinition.fromJson(
            (value as Map).cast<String, Object?>(),
          ),
      ],
      weeklyRuleSets: [
        for (final value in (json['weeklyRuleSets'] as List? ?? const []))
          WeeklyRuleSetDefinition.fromJson(
            (value as Map).cast<String, Object?>(),
          ),
      ],
    );
  }
}

const vanguardBoosterId = 'booster.vanguard';

const boosterDefinitions = <BoosterDefinition>[
  BoosterDefinition(
    id: vanguardBoosterId,
    name: 'Vanguard Drop',
    description:
        'One Rivetguard soldier waits in every lane when the wave starts.',
    maxStack: 9,
  ),
];

const winStreakName = 'Overclock Streak';
const winStreakMaxLevel = 3;
const streakSoldierLaneOrder = [1, 0, 2];

const starChests = <StarChest>[
  StarChest(
    stars: 6,
    reward: RewardBundle(scrap: 10, boosters: {vanguardBoosterId: 1}),
  ),
  StarChest(
    stars: 12,
    reward: RewardBundle(scrap: 15, boosters: {vanguardBoosterId: 1}),
  ),
  StarChest(
    stars: 18,
    reward: RewardBundle(scrap: 20, boosters: {vanguardBoosterId: 2}),
  ),
  StarChest(
    stars: 24,
    reward: RewardBundle(scrap: 25, boosters: {vanguardBoosterId: 2}),
  ),
  StarChest(
    stars: 30,
    reward: RewardBundle(scrap: 30, boosters: {vanguardBoosterId: 3}),
  ),
  StarChest(
    stars: 36,
    reward: RewardBundle(scrap: 40, boosters: {vanguardBoosterId: 3}),
  ),
];

const loginTrackName = 'Supply Log';
const loginTrackDays = <RewardBundle>[
  RewardBundle(scrap: 3),
  RewardBundle(boosters: {vanguardBoosterId: 1}),
  RewardBundle(scrap: 5),
  RewardBundle(scrap: 5),
  RewardBundle(boosters: {vanguardBoosterId: 1}),
  RewardBundle(scrap: 8),
  RewardBundle(scrap: 4, boosters: {vanguardBoosterId: 2}),
];

int boosterMaxStack(String id) =>
    boosterDefinitions.where((b) => b.id == id).firstOrNull?.maxStack ?? 0;

/// Lanes that receive a free soldier at wave start, in spawn order: streak
/// soldiers first (following [streakSoldierLaneOrder]), then one per lane for
/// an equipped Vanguard Drop.
List<int> openingSoldierLanes({
  required int streakLevel,
  required bool vanguard,
}) => [
  ...streakSoldierLaneOrder.take(streakLevel.clamp(0, winStreakMaxLevel)),
  if (vanguard) ...[0, 1, 2],
];

/// IDs from 90000 are reserved for opening soldiers so they never collide with
/// gear outputs or enemies.
const openingSoldierFirstId = 90000;

/// The [index]th opening soldier, standing at the fortress in [lane], with a
/// Rivetguard Press soldier's stats. The Unreal core uses the same values
/// (`OpeningSoldier` in GearboundCore/Progression.h), checked against
/// shared/test-fixtures/mission_checkpoint_cases.json.
Combatant openingSoldier(int index, int lane) => Combatant(
  id: openingSoldierFirstId + index,
  faction: CombatFaction.friendly,
  lane: lane,
  positionMm: 0,
  health: 30,
  armor: 1,
  damage: 5,
  attackRangeMm: 250,
  movementMmPerTick: 40,
  attackIntervalTicks: 24,
);

String describeReward(RewardBundle reward) {
  final parts = <String>[
    if (reward.scrap > 0) '${reward.scrap} scrap',
    for (final entry in reward.boosters.entries)
      if (entry.value > 0)
        '${entry.value}× ${boosterDefinitions.firstWhere((b) => b.id == entry.key).name}',
  ];
  return parts.join(' + ');
}
