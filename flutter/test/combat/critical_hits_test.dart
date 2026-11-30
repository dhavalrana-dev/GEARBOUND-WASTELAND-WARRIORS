import 'dart:convert';
import 'dart:io';

import 'package:flutter_test/flutter_test.dart';
import 'package:gearbound/combat/combat_simulation.dart';
import 'package:gearbound/core/seeded_random.dart';

void main() {
  test('combat critical tuning matches shared gear rules', () {
    final rules = CombatRules.fromGearRulesJson(
      File('../shared/configs/gear_rules.json').readAsStringSync(),
    );
    final root = jsonDecode(
      File('../shared/configs/gear_rules.json').readAsStringSync(),
    ) as Map<String, Object?>;
    final simulation = root['simulation'] as Map<String, Object?>;
    expect(rules.criticalChancePercent, simulation['criticalChancePercent']);
    expect(
      rules.criticalDamageMultiplier,
      simulation['criticalDamageMultiplier'],
    );
  });

  test('stable ID seeds match the cross-engine FNV/fmix rule', () {
    expect(seedFromStableId('wave-copperwash-01'), 2680330610);
  });

  test('critical rolls resolve in target then attacker order', () {
    final combat = CombatSimulation(
      rules: const CombatRules(
        criticalChancePercent: 10,
        criticalDamageMultiplier: 2,
      ),
      randomSeed: 42,
    );
    combat.add(
      Combatant(
        id: 1,
        faction: CombatFaction.friendly,
        lane: 1,
        positionMm: 1000,
        health: 100,
        armor: 0,
        damage: 10,
        attackRangeMm: 100,
        movementMmPerTick: 0,
        attackIntervalTicks: 10,
      ),
    );
    combat.add(
      Combatant(
        id: 2,
        faction: CombatFaction.enemy,
        lane: 1,
        positionMm: 1000,
        health: 100,
        armor: 0,
        damage: 5,
        attackRangeMm: 100,
        movementMmPerTick: 0,
        attackIntervalTicks: 10,
      ),
    );

    combat.tick();

    expect(combat.lastCriticalHits, [(attackerId: 2, targetId: 1)]);
    expect(combat.combatants[0].health, 90);
    expect(combat.combatants[1].health, 90);
    expect(combat.randomDraws, 2);
  });

  test('disabled criticals preserve damage and consume no random draws', () {
    final combat = CombatSimulation(randomSeed: 42);
    combat.add(
      Combatant(
        id: 1,
        faction: CombatFaction.friendly,
        lane: 1,
        positionMm: 1000,
        health: 100,
        armor: 0,
        damage: 10,
        attackRangeMm: 100,
        movementMmPerTick: 0,
        attackIntervalTicks: 10,
      ),
    );
    combat.add(
      Combatant(
        id: 2,
        faction: CombatFaction.enemy,
        lane: 1,
        positionMm: 1000,
        health: 100,
        armor: 0,
        damage: 5,
        attackRangeMm: 100,
        movementMmPerTick: 0,
        attackIntervalTicks: 10,
      ),
    );

    combat.tick();

    expect(combat.lastCriticalHits, isEmpty);
    expect(combat.combatants[0].health, 95);
    expect(combat.combatants[1].health, 90);
    expect(combat.randomDraws, 0);
  });
}
