import '../economy/wallet.dart';

/// One reward a mission actually paid through the wallet ledger, summed by
/// asset and source (first clear, contracts, weekly bonuses).
class MissionGrant {
  const MissionGrant({
    required this.asset,
    required this.source,
    required this.amount,
  });

  final String asset;
  final String source;
  final int amount;
}

/// Grants recorded after [startSequence], the wallet sequence when the mission
/// (or its resume) began. Ledger entries are numbered `txn-<sequence>`; the
/// ledger keeps only its newest entries, so positions are not used. Battle
/// scrap is spent inside the mission and is never a grant. The Unreal client
/// does the same (`FGearboundBattleState::CollectResultGrants`).
List<MissionGrant> missionGrantsSince(Wallet wallet, int startSequence) {
  final totals = <(String, String), int>{};
  for (final entry in wallet.ledger) {
    final id = entry.transactionId;
    final number = id.startsWith('txn-') ? int.tryParse(id.substring(4)) : null;
    if (number == null ||
        number <= startSequence ||
        entry.type != 'grant' ||
        entry.amount <= 0) {
      continue;
    }
    final key = (entry.asset, entry.source);
    totals[key] = (totals[key] ?? 0) + entry.amount;
  }
  return [
    for (final MapEntry(key: (asset, source), :value) in totals.entries)
      MissionGrant(asset: asset, source: source, amount: value),
  ];
}

/// One line per grant, e.g. `+6 SCRAP · FIRST CLEAR`; `NO NEW REWARDS` when
/// nothing was paid, and a total when more than four lines would not fit.
List<String> missionGrantLines(List<MissionGrant> grants) {
  if (grants.isEmpty) return const ['NO NEW REWARDS'];
  if (grants.length > 4) {
    final scrap = grants
        .where((g) => g.asset == 'workshop_scrap')
        .fold(0, (sum, g) => sum + g.amount);
    return ['+$scrap SCRAP · ${grants.length} REWARDS'];
  }
  String words(String id) => id
      .replaceFirst('booster.', '')
      .replaceAll(RegExp('[_.-]'), ' ')
      .toUpperCase();
  return [
    for (final g in grants)
      '+${g.amount} '
          '${g.asset == 'workshop_scrap' ? 'SCRAP' : '${words(g.asset)} BOOSTER'}'
          ' · '
          '${switch (g.source) {
            'campaign' => 'FIRST CLEAR',
            'weekly_rule_set' => 'WEEKLY RULE BONUS',
            final other => words(other),
          }}',
  ];
}
