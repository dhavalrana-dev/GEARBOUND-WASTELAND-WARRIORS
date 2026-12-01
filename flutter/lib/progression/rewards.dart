/// Earn-only reward tuning mirrored from shared/events/progression_rewards.json.
/// test/progression/rewards_parity_test.dart fails if the two drift apart.
library;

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

class ProgressionContractRules {
  const ProgressionContractRules({
    required this.dailyPool,
    required this.weeklyPool,
    required this.weeklyCompletionChest,
  });

  final List<ContractDefinition> dailyPool;
  final List<ContractDefinition> weeklyPool;
  final RewardBundle weeklyCompletionChest;

  List<ContractDefinition> dailyFor(int unlockedLevelIndex) => [
    for (final task in dailyPool)
      if (task.availableFromLevelIndex <= unlockedLevelIndex) task,
  ];

  List<ContractDefinition> weeklyFor(int unlockedLevelIndex) => [
    for (final task in weeklyPool)
      if (task.availableFromLevelIndex <= unlockedLevelIndex) task,
  ];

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
      weeklyPool: contracts('weeklyContracts'),
      weeklyCompletionChest: RewardBundle(
        scrap: chest['scrap'] as int,
        boosters: boosters.map((key, value) => MapEntry(key, value as int)),
      ),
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

String describeReward(RewardBundle reward) {
  final parts = <String>[
    if (reward.scrap > 0) '${reward.scrap} scrap',
    for (final entry in reward.boosters.entries)
      if (entry.value > 0)
        '${entry.value}× ${boosterDefinitions.firstWhere((b) => b.id == entry.key).name}',
  ];
  return parts.join(' + ');
}
