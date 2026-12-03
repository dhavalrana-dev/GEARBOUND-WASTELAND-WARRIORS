import 'package:flutter_test/flutter_test.dart';
import 'package:gearbound/progression/campaign_progress.dart';
import 'package:gearbound/progression/mission_grants.dart';

void main() {
  final at = DateTime.utc(2026, 12, 3, 9);

  test('a first clear lists exactly the ledger grants it paid', () {
    final progress = CampaignProgress();
    final start = progress.wallet.sequence;
    final scrapBefore = progress.scrap;
    expect(progress.recordVictory('copperwash-01', 3, at: at), isTrue);

    final grants = missionGrantsSince(progress.wallet, start);
    final lines = missionGrantLines(grants);
    expect(lines, contains('+6 SCRAP · FIRST CLEAR'));
    final listed = grants
        .where((g) => g.asset == 'workshop_scrap')
        .fold(0, (sum, g) => sum + g.amount);
    expect(listed, progress.scrap - scrapBefore);
  });

  test('a replay pays nothing new and says so', () {
    final progress = CampaignProgress();
    progress.recordVictory('copperwash-01', 3, at: at);
    final start = progress.wallet.sequence;
    progress.recordVictory('copperwash-01', 3, at: at);
    expect(missionGrantsSince(progress.wallet, start), isEmpty);
    expect(missionGrantLines(const []), ['NO NEW REWARDS']);
  });

  test('lines name boosters and sources; more than four become a total', () {
    const four = [
      MissionGrant(
        asset: 'workshop_scrap',
        source: 'daily_contract',
        amount: 8,
      ),
      MissionGrant(
        asset: 'workshop_scrap',
        source: 'weekly_rule_set',
        amount: 4,
      ),
      MissionGrant(asset: 'booster.vanguard', source: 'star_chest', amount: 1),
      MissionGrant(asset: 'workshop_scrap', source: 'campaign', amount: 6),
    ];
    expect(missionGrantLines(four), [
      '+8 SCRAP · DAILY CONTRACT',
      '+4 SCRAP · WEEKLY RULE BONUS',
      '+1 VANGUARD BOOSTER · STAR CHEST',
      '+6 SCRAP · FIRST CLEAR',
    ]);
    final five = [
      ...four,
      const MissionGrant(
        asset: 'workshop_scrap',
        source: 'weekly_contract',
        amount: 24,
      ),
    ];
    expect(missionGrantLines(five), ['+42 SCRAP · 5 REWARDS']);
  });
}
