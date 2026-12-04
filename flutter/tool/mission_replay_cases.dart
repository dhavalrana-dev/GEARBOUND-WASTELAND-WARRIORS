// ignore_for_file: avoid_print

/// Generates or checks shared/test-fixtures/mission_replay_cases.json: whole
/// campaign missions (workshop, waves, opening soldiers, hero commands) that
/// both engines replay from the same seed, data and commands (GB-088).
///
///   dart run tool/mission_replay_cases.dart          # rewrite the fixture
///   dart run tool/mission_replay_cases.dart --check  # fail if it is stale
///
/// The generator plays each case with a fixed build policy and hero policy and
/// records every command it issued, so a replay needs no policy of its own:
/// workshop ops with their results, then per wave the hero commands keyed by
/// the elapsed tick they were issued at (applied before that tick) and the
/// state when the wave ended. The mission glue mirrors workshop_screen.dart:
/// lock the workshop, refresh the network, deploy opening soldiers before
/// wave 1, start; at each intermission pay the wave reward into the workshop.
/// Replayed by test/features/mission_replay_test.dart and the Unreal core
/// parity group MissionReplay.
library;

import 'dart:convert';
import 'dart:io';

import 'package:gearbound/combat/battle_session.dart';
import 'package:gearbound/combat/combat_simulation.dart';
import 'package:gearbound/data/shared_rules.dart';
import 'package:gearbound/features/workshop/workshop_controller.dart';
import 'package:gearbound/mechanical/gear_network.dart';
import 'package:gearbound/progression/rewards.dart';

const fixturePath = '../shared/test-fixtures/mission_replay_cases.json';

/// Elapsed-tick cap per wave, far above any authored wave.
const maxWaveTicks = 30 * 600;

/// Cases: route node, shop seed, opening soldiers (streak level and Vanguard)
/// and whether the build policy runs.
const cases = <Map<String, Object>>[
  {
    'id': 'copperwash-01-build',
    'node': 'copperwash-01',
    'seed': 11,
    'streak': 0,
    'vanguard': false,
    'build': true,
  },
  {
    'id': 'copperwash-01-streak-vanguard',
    'node': 'copperwash-01',
    'seed': 23,
    'streak': 2,
    'vanguard': true,
    'build': true,
  },
  {
    'id': 'copperwash-02-build',
    'node': 'copperwash-02',
    'seed': 5,
    'streak': 1,
    'vanguard': false,
    'build': true,
  },
  {
    'id': 'copperwash-01-starter-board',
    'node': 'copperwash-01',
    'seed': 3,
    'streak': 0,
    'vanguard': false,
    'build': false,
  },
];

class SharedData {
  SharedData(String Function(String rel) read)
    : catalog = loadGears(read('gears/starter_gears.json')),
      shop = loadShop(read('economy/shop.json')),
      rules = WorkshopRules.fromJson(read('configs/gear_rules.json')),
      combatRules = CombatRules.fromGearRulesJson(
        read('configs/gear_rules.json'),
      ),
      enemies = loadEnemies(read('enemies/enemies.json')),
      _read = read;

  final List<GearDefinition> catalog;
  final ShopConfig shop;
  final WorkshopRules rules;
  final CombatRules combatRules;
  final List<EnemyDefinition> enemies;
  final String Function(String rel) _read;

  /// A route node's waves with their route IDs (SharedContent.encounterWavesFor).
  List<WaveDefinition> wavesFor(String nodeId) {
    final route = jsonDecode(
      _read('missions/campaign_route.json'),
    ) as Map<String, Object?>;
    final node = (route['nodes'] as List)
        .cast<Map<String, Object?>>()
        .firstWhere((n) => n['id'] == nodeId);
    final authored = loadMissionWaves(_read(node['mission'] as String));
    final ids = (node['waveIds'] as List).cast<String>();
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
}

int _laneOfRow(int row) => row <= 1 ? 0 : (row == 2 ? 1 : 2);

String _phaseName(BattlePhase phase) => phase.name;

Map<String, Object?> _waveState(
  BattleSession session,
  WorkshopController workshop,
) {
  final alive = session.combat.combatants.where((u) => u.isAlive).toList()
    ..sort((a, b) => a.id.compareTo(b.id));
  return {
    'phase': _phaseName(session.phase),
    'waveIndex': session.waveIndex,
    'ticks': session.elapsedTicks,
    'fortress': session.combat.fortressHealth,
    'heroSp': session.heroSp,
    'scrapReward': session.scrapReward,
    'battleScrap': workshop.battleScrap,
    'units': [
      for (final u in alive) [u.id, u.lane, u.positionMm, u.health],
    ],
  };
}

/// Plays one case and returns its fixture entry.
Map<String, Object?> playCase(Map<String, Object> c, SharedData data) {
  final board = GearBoard();
  final workshop = WorkshopController(
    board: board,
    catalog: data.catalog,
    shop: data.shop,
    rules: data.rules,
    seed: c['seed']! as int,
    clock: () => DateTime.utc(2026),
  );
  final waves = data.wavesFor(c['node']! as String);
  final session = BattleSession(
    board: board,
    network: GearNetwork.rebuild(board),
    wave: waves.first,
    laterWaves: waves.skip(1).toList(),
    combat: CombatSimulation(worldLengthMm: 10000, rules: data.combatRules),
  );
  final ops = <Map<String, Object?>>[];
  void record(Map<String, Object?> op, WorkshopAction result) =>
      ops.add({...op, 'result': result.name});

  void build() {
    for (var guard = 0; guard < 60; guard++) {
      final hand = workshop.hand;
      if (hand != null) {
        // Rows feed lanes 0,0,1,2,2; rows of lanes no press covers come first.
        final covered = <int>{
          for (final n in board.nodes)
            if (n.definitionId == 'unit.rivetguard') _laneOfRow(n.y),
        };
        final rows = [3, 1, 2, 4, 0]
          ..sort((a, b) {
            final ca = covered.contains(_laneOfRow(a)) ? 1 : 0;
            final cb = covered.contains(_laneOfRow(b)) ? 1 : 0;
            return ca - cb;
          });
        ({int x, int y})? target;
        for (final y in rows) {
          for (var x = 0; x < 5 && target == null; x++) {
            if (board.at(x, y) != null) continue;
            final preview = workshop.previewAt(x, y);
            if (preview.valid && preview.state == NetworkState.powered) {
              target = (x: x, y: y);
            }
          }
          if (target != null) break;
        }
        if (target == null) {
          record({'op': 'cancel'}, workshop.cancelHand());
          return;
        }
        record({
          'op': 'tap',
          'x': target.x,
          'y': target.y,
        }, workshop.tapCell(target.x, target.y));
        continue;
      }
      // Drag a gear onto an identical twin feeding the same lane.
      final nodes = board.nodes.toList()
        ..sort((a, b) => a.y != b.y ? a.y - b.y : a.x - b.x);
      Map<String, Object?>? merge;
      for (final a in nodes) {
        for (final b in nodes) {
          if (identical(a, b) || merge != null) continue;
          if (a.definitionId != b.definitionId ||
              a.tier != b.tier ||
              a.tier >= 3 ||
              a.kind == GearKind.core) {
            continue;
          }
          if (_laneOfRow(a.y) != _laneOfRow(b.y)) continue;
          merge = {
            'op': 'drop',
            'from': [a.x, a.y],
            'to': [b.x, b.y],
          };
        }
      }
      if (merge != null) {
        final from = merge['from']! as List<int>;
        final to = merge['to']! as List<int>;
        record(
          merge,
          workshop.drop((x: from[0], y: from[1]), (x: to[0], y: to[1])),
        );
        continue;
      }
      final presses = board.nodes
          .where((n) => n.definitionId == 'unit.rivetguard')
          .length;
      int? slot;
      for (var i = 0; i < workshop.offers.length && slot == null; i++) {
        final id = workshop.offers[i];
        if (id == null ||
            workshop.definitionFor(id).cost > workshop.battleScrap) {
          continue;
        }
        if (presses < 3 && id != 'unit.rivetguard') continue;
        slot = i;
      }
      if (slot != null) {
        record({'op': 'buy', 'slot': slot}, workshop.buy(slot));
        continue;
      }
      if (presses < 3 &&
          !workshop.allHeld &&
          workshop.battleScrap - workshop.rerollPrice >= 5) {
        record({'op': 'reroll'}, workshop.reroll());
        continue;
      }
      if (presses >= 3) return;
      // Not enough scrap for a press: buy anything affordable instead, once.
      for (var i = 0; i < workshop.offers.length; i++) {
        final id = workshop.offers[i];
        if (id != null &&
            workshop.definitionFor(id).cost <= workshop.battleScrap) {
          record({'op': 'buy', 'slot': i}, workshop.buy(i));
          break;
        }
      }
      if (workshop.hand == null) return;
    }
  }

  final lanes = openingSoldierLanes(
    streakLevel: c['streak']! as int,
    vanguard: c['vanguard']! as bool,
  );
  var intermissionsHandled = 0;
  for (var guard = 0; guard < waves.length; guard++) {
    if (c['build']! as bool) build();
    final first = session.phase == BattlePhase.preparation;
    // workshop_screen._startWave: lock, refresh the network, soldiers before wave 1, start.
    workshop.lock();
    session.refreshNetwork();
    if (first) {
      for (var i = 0; i < lanes.length; i++) {
        session.combat.add(openingSoldier(i, lanes[i]));
      }
    }
    final started = session.start();
    final commands = <Map<String, Object?>>[];
    while (session.phase == BattlePhase.combat &&
        session.elapsedTicks < maxWaveTicks * waves.length) {
      final tick = session.elapsedTicks;
      // Hero policy: every half second, follow the enemy nearest the fortress; use the special when ready.
      if (tick % 15 == 0) {
        final hero = session.combat.combatants.firstWhere(
          (u) => u.id == session.heroId,
        );
        final enemies =
            session.combat.combatants
                .where((u) => u.isAlive && u.faction == CombatFaction.enemy)
                .toList()
              ..sort(
                (a, b) => a.positionMm != b.positionMm
                    ? a.positionMm - b.positionMm
                    : a.id - b.id,
              );
        if (hero.isAlive &&
            enemies.isNotEmpty &&
            enemies.first.lane != hero.lane &&
            session.moveHeroToLane(enemies.first.lane)) {
          commands.add({'tick': tick, 'lane': enemies.first.lane});
        }
        if (session.useHeroSpecial()) {
          commands.add({'tick': tick, 'special': true});
        }
      }
      session.tick();
    }
    if (session.phase == BattlePhase.intermission &&
        intermissionsHandled <= session.waveIndex) {
      intermissionsHandled = session.waveIndex + 1;
      workshop.beginIntermission(
        clearedWave: session.waveIndex + 1,
        rewardScrap: session.lastWaveReward,
      );
    }
    ops.add({
      'op': 'wave',
      'opening': first ? lanes : <int>[],
      'started': started,
      'commands': commands,
      'expect': _waveState(session, workshop),
    });
    if (session.phase != BattlePhase.intermission) break;
  }
  final fortress = session.combat.fortressHealth;
  return {
    'id': c['id'],
    'node': c['node'],
    'seed': c['seed'],
    'waveIds': [for (final w in waves) w.id],
    'ops': ops,
    'result': {
      'phase': _phaseName(session.phase),
      'stars': session.phase != BattlePhase.victory
          ? 0
          : (fortress >= 75 ? 3 : (fortress >= 40 ? 2 : 1)),
      'merges': workshop.mergesThisMission,
      'board': [
        for (final n
            in (board.nodes.toList()
              ..sort((a, b) => a.y != b.y ? a.y - b.y : a.x - b.x)))
          '${n.definitionId}@${n.x},${n.y} t${n.tier}',
      ],
    },
  };
}

String generate([String Function(String rel)? read]) {
  final data = SharedData(
    read ?? (rel) => File('../shared/$rel').readAsStringSync(),
  );
  final fixture = {
    'schemaVersion': 1,
    'description':
        'Whole campaign missions replayed from the same seed, data and commands in both engines (GB-088), generated by flutter/tool/mission_replay_cases.dart. '
        'Per case: a fresh workshop with the shop seed and a battle session over the route node waves (IDs from routeWaveId). '
        'Ops: buy(slot), tap(x,y), drop(from,to), reroll, cancel with their workshop results; then wave: lock the workshop, rebuild the network, deploy the opening soldiers (wave 1 only), start, '
        'and each tick apply the commands issued at that elapsed tick (lane or special) before ticking, until the wave ends; at an intermission pay lastWaveReward into the workshop. '
        'expect is the state when the wave ended: living units as [id, lane, positionMm, health] in id order.',
    'cases': [for (final c in cases) playCase(c, data)],
  };
  return '${const JsonEncoder.withIndent('  ').convert(fixture)}\n';
}

void main(List<String> args) {
  final text = generate();
  final file = File(fixturePath);
  if (args.contains('--check')) {
    if (!file.existsSync() || file.readAsStringSync() != text) {
      print(
        'mission_replay_cases.json is stale: run dart run tool/mission_replay_cases.dart',
      );
      exitCode = 1;
      return;
    }
    print('mission_replay_cases.json is up to date');
    return;
  }
  file.writeAsStringSync(text);
  final decoded = jsonDecode(text) as Map<String, Object?>;
  for (final c in (decoded['cases'] as List).cast<Map<String, Object?>>()) {
    final waves = (c['ops'] as List)
        .cast<Map<String, Object?>>()
        .where((o) => o['op'] == 'wave')
        .length;
    print(
      '${c['id']}: ${(c['result'] as Map)['phase']}, ${(c['result'] as Map)['stars']} stars, $waves waves, ${(c['ops'] as List).length} ops',
    );
  }
}
