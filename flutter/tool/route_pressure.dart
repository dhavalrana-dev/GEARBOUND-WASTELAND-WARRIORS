// ignore_for_file: avoid_print

/// Route pressure probe (GB-051): plays every campaign route node with three
/// reference builds and a fixed hero policy, and writes the measured outcome
/// per wave to docs/ROUTE_PRESSURE.md.
///
///   dart run tool/route_pressure.dart          # rewrite the report
///   dart run tool/route_pressure.dart --check  # fail if it is stale
///
/// Builds (the starter board is the wayfarer core at 0,2 and a rivetguard
/// press at 1,2 feeding the middle lane):
///   starter   - nothing bought.
///   minimum   - the 12 starting scrap buys two presses covering both side
///               lanes (0,1 and 0,3); nothing is bought later.
///   invested  - the minimum build, then the wave rewards buy a third side
///               press (1,3) before wave 2 and a ratchet booster (1,1) before
///               wave 3. The probe checks that each purchase is affordable
///               from the starting scrap and the wave rewards actually paid.
/// Hero policy (as in mission_replay_cases.dart): follow the enemy nearest
/// the fortress and use the special when it is ready, deciding every 9, 15, 21
/// or 30 ticks. Close fights swing with that timing, so each build is played
/// at all four speeds and judged by the median.
/// Stars follow the campaign rule: 3 at fortress 75+, 2 at 40+, else 1.
library;

import 'dart:convert';
import 'dart:io';

import 'package:gearbound/combat/battle_session.dart';
import 'package:gearbound/combat/combat_simulation.dart';
import 'package:gearbound/data/shared_rules.dart';
import 'package:gearbound/features/workshop/workshop_controller.dart';
import 'package:gearbound/mechanical/gear_network.dart';

const reportPath = '../docs/ROUTE_PRESSURE.md';
const maxWaveTicks = 30 * 600;

String _read(String rel) => File('../shared/$rel').readAsStringSync();

class Placement {
  const Placement(this.definitionId, this.x, this.y, this.cost);
  final String definitionId;
  final int x;
  final int y;
  final int cost;
}

const press = 'unit.rivetguard';
const booster = 'boost.ratchet';

/// Purchases made before each wave (index = wave index).
const builds = <String, List<List<Placement>>>{
  'starter': [],
  'minimum': [
    [Placement(press, 0, 1, 5), Placement(press, 0, 3, 5)],
  ],
  'invested': [
    [Placement(press, 0, 1, 5), Placement(press, 0, 3, 5)],
    [Placement(press, 1, 3, 5)],
    [Placement(booster, 1, 1, 4)],
  ],
};

class WaveResult {
  WaveResult(this.phase, this.fortress, this.ticks);
  final BattlePhase phase;
  final int fortress;
  final int ticks;
}

class NodeResult {
  NodeResult(this.waves, this.affordable);
  final List<WaveResult> waves;
  final bool affordable;

  BattlePhase get phase => waves.last.phase;
  int get fortress => waves.last.fortress;
  int get stars => phase != BattlePhase.victory
      ? 0
      : fortress >= 75
      ? 3
      : fortress >= 40
      ? 2
      : 1;
}

/// Hero reaction speeds, in ticks between hero decisions (0.3 s to 1 s). The
/// outcome of a close fight swings with the hero's timing, so every build is
/// played with each and summarised by the median.
const heroReactionTicks = [9, 15, 21, 30];

/// One build's results across the hero reaction speeds.
class Spread {
  Spread(this.runs);
  final List<NodeResult> runs;

  List<int> get _sorted => [for (final r in runs) r.stars]..sort();

  /// The lower median of the stars (0 = defeat).
  int get median => _sorted[(_sorted.length - 1) ~/ 2];
  int get worst => _sorted.first;
  int get best => _sorted.last;
  bool get affordable => runs.every((r) => r.affordable);
}

class RouteProbe {
  RouteProbe()
    : rules = WorkshopRules.fromJson(_read('configs/gear_rules.json')),
      combatRules = CombatRules.fromGearRulesJson(
        _read('configs/gear_rules.json'),
      ),
      enemies = loadEnemies(_read('enemies/enemies.json')),
      startingScrap =
          (jsonDecode(_read('economy/shop.json'))
                  as Map<String, Object?>)['startingScrap']!
              as int,
      route =
          ((jsonDecode(_read('missions/campaign_route.json'))
                      as Map<String, Object?>)['nodes']!
                  as List)
              .cast<Map<String, Object?>>();

  final WorkshopRules rules;
  final CombatRules combatRules;
  final List<EnemyDefinition> enemies;
  final int startingScrap;
  final List<Map<String, Object?>> route;

  List<String> get nodeIds => [for (final n in route) n['id']! as String];

  List<WaveDefinition> wavesFor(String nodeId) {
    final node = route.firstWhere((n) => n['id'] == nodeId);
    final authored = loadMissionWaves(_read(node['mission']! as String));
    final ids = (node['waveIds']! as List).cast<String>();
    return [
      for (var i = 0; i < ids.length; i++)
        () {
          final built = buildWave(
            authored.firstWhere((w) => w.id == ids[i]),
            enemies,
          );
          return WaveDefinition(
            id: routeWaveId(nodeId, i),
            spawns: built.spawns,
            rewardScrap: built.rewardScrap,
          );
        }(),
    ];
  }

  GearNode _node(Placement p) {
    if (p.definitionId == booster) {
      return GearNode(
        id: 'b${p.x}${p.y}',
        definitionId: booster,
        kind: GearKind.booster,
        x: p.x,
        y: p.y,
        localPorts: Direction.values.toSet(),
      );
    }
    return GearNode(
      id: 'p${p.x}${p.y}',
      definitionId: press,
      kind: GearKind.output,
      x: p.x,
      y: p.y,
      localPorts: Direction.values.toSet(),
      baseIntervalTicks: 90,
      outputKind: GearOutputKind.spawnInfantry,
      targetLane: rules.laneForRow(p.y),
    );
  }

  NodeResult play(String nodeId, List<List<Placement>> build, int heroEvery) =>
      playWaves(wavesFor(nodeId), build, heroEvery);

  /// The build under every hero reaction speed.
  Spread spread(List<WaveDefinition> waves, List<List<Placement>> build) =>
      Spread([
        for (final every in heroReactionTicks) playWaves(waves, build, every),
      ]);

  /// Plays the given waves (a route node's, or a candidate during tuning).
  NodeResult playWaves(
    List<WaveDefinition> waves,
    List<List<Placement>> build,
    int heroEvery,
  ) {
    final board = GearBoard()
      ..place(
        GearNode(
          id: 'core',
          definitionId: 'core.wayfarer',
          kind: GearKind.core,
          x: 0,
          y: 2,
          localPorts: Direction.values.toSet(),
        ),
      )
      ..place(_node(const Placement(press, 1, 2, 0)));
    final session = BattleSession(
      board: board,
      network: GearNetwork.rebuild(board),
      wave: waves.first,
      laterWaves: waves.skip(1).toList(),
      combat: CombatSimulation(worldLengthMm: 10000, rules: combatRules),
    );
    var scrap = startingScrap;
    var affordable = true;
    final results = <WaveResult>[];
    for (var wave = 0; wave < waves.length; wave++) {
      if (wave < build.length) {
        for (final p in build[wave]) {
          scrap -= p.cost;
          if (scrap < 0) affordable = false;
          board.place(_node(p));
        }
        session.refreshNetwork();
      }
      final startTick = session.elapsedTicks;
      session.start();
      while (session.phase == BattlePhase.combat &&
          session.elapsedTicks - startTick < maxWaveTicks) {
        if (session.elapsedTicks % heroEvery == 0) _drive(session);
        session.tick();
      }
      results.add(
        WaveResult(
          session.phase,
          session.combat.fortressHealth,
          session.elapsedTicks - startTick,
        ),
      );
      if (session.phase != BattlePhase.intermission) break;
      scrap += session.lastWaveReward;
    }
    return NodeResult(results, affordable);
  }

  void _drive(BattleSession session) {
    final hero = session.combat.combatants.firstWhere(
      (u) => u.id == session.heroId,
    );
    final foes =
        session.combat.combatants
            .where((u) => u.isAlive && u.faction == CombatFaction.enemy)
            .toList()
          ..sort(
            (a, b) => a.positionMm != b.positionMm
                ? a.positionMm - b.positionMm
                : a.id - b.id,
          );
    if (hero.isAlive && foes.isNotEmpty && foes.first.lane != hero.lane) {
      session.moveHeroToLane(foes.first.lane);
    }
    session.useHeroSpecial();
  }
}

String _stars(int stars) => stars == 0 ? 'defeat' : '$stars★';

String _cell(Spread spread) {
  final runs = [for (final r in spread.runs) _stars(r.stars)].join(' / ');
  return '**${_stars(spread.median)}** ($runs)${spread.affordable ? '' : ' UNAFFORDABLE'}';
}

String report(RouteProbe probe) {
  final b = StringBuffer()
    ..writeln('# Route pressure probe')
    ..writeln()
    ..writeln(
      'Generated by `flutter/tool/route_pressure.dart` (GB-051, task 7.4); '
      'do not edit by hand. Check with `dart run tool/route_pressure.dart --check`.',
    )
    ..writeln()
    ..writeln(
      'Every route node played headless with three reference builds and an '
      'active hero (follow the enemy nearest the fortress, special when '
      'ready), once for each hero reaction speed (every 9, 15, 21 and 30 '
      'ticks). Each cell gives the median result in bold, then the four runs '
      'in that order. Stars: 3 at fortress 75+, 2 at 40+, else 1; defeat is a '
      'lost fortress.',
    )
    ..writeln()
    ..writeln(
      '- **starter**: the starter board only (core and one middle-lane press).',
    )
    ..writeln(
      '- **minimum**: the starting 12 scrap buys presses on both side lanes; '
      'nothing later.',
    )
    ..writeln(
      '- **invested**: the minimum build, then a third side press before wave '
      '2 and a ratchet booster before wave 3, paid from the wave rewards.',
    )
    ..writeln()
    ..writeln('| Node | Waves | starter | minimum | invested |')
    ..writeln('|---|---|---|---|---|');
  for (final id in probe.nodeIds) {
    final cells = [
      for (final build in builds.values)
        _cell(probe.spread(probe.wavesFor(id), build)),
    ];
    b.writeln('| $id | ${probe.wavesFor(id).length} | ${cells.join(' | ')} |');
  }
  return b.toString();
}

void main(List<String> args) {
  final text = report(RouteProbe());
  final file = File(reportPath);
  if (args.contains('--check')) {
    if (!file.existsSync() || file.readAsStringSync() != text) {
      print(
        'docs/ROUTE_PRESSURE.md is stale; run dart run tool/route_pressure.dart',
      );
      exitCode = 1;
      return;
    }
    print('route pressure report up to date');
    return;
  }
  file.writeAsStringSync(text);
  print(text);
}
