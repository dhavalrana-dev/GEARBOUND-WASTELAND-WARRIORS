import 'dart:async';

import 'package:flutter/material.dart';
import 'package:flame/game.dart' show GameWidget;

import '../../combat/battle_session.dart';
import '../../combat/combat_simulation.dart';
import '../../data/shared_content.dart';
import '../../game/gearbound_game.dart';
import '../../mechanical/gear_network.dart';
import '../../progression/campaign_progress.dart';
import '../../progression/encounters.dart';
import '../../progression/mission_grants.dart';
import '../../progression/rewards.dart';
import '../../design_system/tokens.dart';
import 'mission_snapshot.dart';
import 'workshop_controller.dart';

class WorkshopScreen extends StatefulWidget {
  const WorkshopScreen({
    required this.levelIndex,
    required this.progress,
    required this.onProgressSaved,
    this.content,
    this.shopSeed,
    this.reviewArtwork = false,
    this.resume,
    this.onCheckpoint,
    super.key,
  });
  final int levelIndex;

  /// Wave-boundary checkpoint to resume (from an interrupted session).
  final MissionSnapshot? resume;

  /// Saves the mission checkpoint, or clears it when given null.
  final Future<void> Function(MissionSnapshot?)? onCheckpoint;

  /// Fixed shop seed for tests; production seeds from the clock.
  final int? shopSeed;
  final bool reviewArtwork;
  final CampaignProgress progress;
  final SharedContent? content;
  final Future<void> Function(CampaignProgress) onProgressSaved;

  @override
  State<WorkshopScreen> createState() => _WorkshopScreenState();
}

class _WorkshopScreenState extends State<WorkshopScreen> {
  late final GearboundGame _game;
  late final GearBoard _board;
  late final BattleSession _session;
  late GearNetworkResult _network;
  WorkshopController? _workshop;
  late final List<WaveDefinition> _waves;
  int _intermissionsHandled = 0;

  /// Board edits are allowed before the first wave and between waves.
  bool get _canEdit =>
      _session.phase == BattlePhase.preparation ||
      _session.phase == BattlePhase.intermission;

  /// Board cell a drag started from; null while dragging the hand gear.
  ({int x, int y})? _dragFrom;
  String? _notice;
  bool _resultRecorded = false;

  /// Wallet sequence when this mission (or its resume) began; ledger grants
  /// after it are what the result lists.
  late final int _missionWalletSequence;

  /// The grants this mission actually paid, set once the result is recorded.
  /// Battle scrap is spent inside the mission and is never listed.
  List<String>? _resultGrantLines;
  bool _useVanguard = false;
  bool _usedVanguardThisMission = false;
  int _poweredGearCountForMission = 0;
  int _openingSoldiers = 0;

  @override
  void initState() {
    super.initState();
    _missionWalletSequence = widget.progress.wallet.sequence;
    final content = widget.content;
    _waves = encounterWavesForLevel(widget.levelIndex, content: content);
    final resume = _validResume(widget.resume, content);
    if (widget.resume != null && resume == null) {
      // Unusable checkpoint (data changed, other level): start fresh.
      unawaited(widget.onCheckpoint?.call(null));
    }
    if (content != null && resume != null) {
      _board = GearBoard();
      for (final node in resume.board) {
        _board.place(node);
      }
      _workshop = WorkshopController.restore(
        board: _board,
        catalog: content.gears,
        shop: content.shop,
        rules: content.workshopRules,
        json: resume.workshop!,
      );
    } else if (content != null) {
      _board = GearBoard();
      _workshop = WorkshopController(
        board: _board,
        catalog: content.gears,
        shop: content.shop,
        rules: content.workshopRules,
        seed:
            widget.shopSeed ??
            (DateTime.now().microsecondsSinceEpoch & 0x7FFFFFFF),
      );
    } else {
      // Shared data failed to load: keep the mission playable on the
      // built-in demo board, without a shop.
      _board = makeStarterBoard();
    }
    _network = GearNetwork.rebuild(_board);
    _session = BattleSession(
      board: _board,
      network: _network,
      wave: _waves.first,
      laterWaves: _waves.skip(1).toList(),
      combat: CombatSimulation(
        worldLengthMm: 10000,
        rules: content?.combatRules ?? CombatRules.disabled,
      ),
    );
    _game = GearboundGame(_session, reviewArtwork: widget.reviewArtwork)
      ..onCellTap = _onCellTap
      ..selectedCell = (() => _workshop?.selected)
      ..isPlacing = (() => _workshop?.hand != null)
      ..onDragStartCell = _onDragStart
      ..onDropCell = _onDrop
      ..onDragCancelled = (() => _dragFrom = null)
      ..previewCell = _previewCell;
    _lifecycle = AppLifecycleListener(onHide: _onAppHidden);
    if (resume != null) _applyResume(resume);
    _game.onSessionChanged = () {
      if (_session.phase == BattlePhase.intermission &&
          _intermissionsHandled <= _session.waveIndex) {
        _intermissionsHandled = _session.waveIndex + 1;
        _workshop?.beginIntermission(
          clearedWave: _session.waveIndex + 1,
          rewardScrap: _session.lastWaveReward,
        );
        _notice =
            'Wave ${_session.waveIndex + 1} cleared: '
            '+${_session.lastWaveReward} battle scrap. Rebuild, then start the next wave.';
        _checkpoint(atIntermission: true, waveIndex: _session.waveIndex);
      }
      if ((_session.phase == BattlePhase.victory ||
              _session.phase == BattlePhase.defeat) &&
          !_resultRecorded) {
        unawaited(widget.onCheckpoint?.call(null));
      }
      if (_session.phase == BattlePhase.victory && !_resultRecorded) {
        _resultRecorded = true;
        final health = _session.combat.fortressHealth;
        final stars = health >= 75
            ? 3
            : health >= 40
            ? 2
            : 1;
        widget.progress.recordVictory(
          campaignLevels[widget.levelIndex].id,
          stars,
          rules:
              widget.content?.progressionContracts ??
              defaultProgressionContractRules,
          poweredGearCount: _poweredGearCountForMission,
          usedVanguard: _usedVanguardThisMission,
          mergeCount: _workshop?.mergesThisMission ?? 0,
        );
        unawaited(widget.onProgressSaved(widget.progress));
      }
      if (_session.phase == BattlePhase.defeat && !_resultRecorded) {
        _resultRecorded = true;
        widget.progress.recordDefeat();
        unawaited(widget.onProgressSaved(widget.progress));
      }
      if (_resultRecorded &&
          _resultGrantLines == null &&
          (_session.phase == BattlePhase.victory ||
              _session.phase == BattlePhase.defeat)) {
        _resultGrantLines = missionGrantLines(
          missionGrantsSince(widget.progress.wallet, _missionWalletSequence),
        );
      }
      if (mounted) setState(() {});
    };
  }

  void _refreshNetwork() {
    _game.refreshNetwork();
    setState(() {
      _network = _session.network;
    });
  }

  void _onCellTap(int x, int y) {
    final workshop = _workshop;
    if (workshop == null || !_canEdit) return;
    _show(workshop.tapCell(x, y));
    _refreshNetwork();
  }

  bool _onDragStart(int x, int y) {
    final workshop = _workshop;
    if (workshop == null || !_canEdit) {
      return false;
    }
    if (workshop.hand != null) {
      _dragFrom = null;
      return true;
    }
    final node = _board.at(x, y);
    if (node == null || node.kind == GearKind.core) return false;
    _dragFrom = (x: x, y: y);
    return true;
  }

  void _onDrop(int x, int y) {
    final workshop = _workshop;
    if (workshop == null) return;
    final from = _dragFrom;
    _dragFrom = null;
    _show(
      from == null ? workshop.tapCell(x, y) : workshop.drop(from, (x: x, y: y)),
    );
    _refreshNetwork();
  }

  ({bool valid, bool powered})? _previewCell(int x, int y) {
    final workshop = _workshop;
    if (workshop == null) return null;
    final preview = workshop.previewAt(x, y, from: _dragFrom);
    return (
      valid: preview.valid,
      powered: preview.state == NetworkState.powered,
    );
  }

  /// One-line status for the selected board gear.
  String? _selectedStatus() {
    final cell = _workshop?.selected;
    final node = cell == null ? null : _board.at(cell.x, cell.y);
    if (node == null) return null;
    final result = _network.nodes[node.id];
    final state = switch (result?.state) {
      NetworkState.powered => 'Powered',
      NetworkState.unpowered =>
        'INACTIVE · No path to core; rotate or move to connect.',
      NetworkState.jammed =>
        'INACTIVE · Gear-loop parity conflict; break the loop.',
      NetworkState.conflicted =>
        'INACTIVE · Multiple cores; isolate this component to one core.',
      null => 'Unknown',
    };
    if (node.outputKind == GearOutputKind.none) {
      return 'Tier ${node.tier} · $state';
    }
    final interval = result?.effectiveIntervalTicks ?? 0;
    final seconds = interval == 0 ? '-' : (interval / 30).toStringAsFixed(1);
    final outputLabel = switch (node.outputKind) {
      GearOutputKind.spawnInfantry => 'one soldier',
      GearOutputKind.fireProjectile => 'one shot',
      GearOutputKind.none => 'output',
    };
    return 'Tier ${node.tier} · $state · lane ${node.targetLane + 1} · $outputLabel every ${seconds}s';
  }

  void _show(WorkshopAction result) {
    _notice = switch (result) {
      WorkshopAction.ok => null,
      WorkshopAction.insufficientScrap => 'Not enough battle scrap.',
      WorkshopAction.occupied => 'That cell is taken.',
      WorkshopAction.notMergeable =>
        'Only identical gears of the same tier merge.',
      WorkshopAction.maxTier => 'That gear is already at its top tier.',
      WorkshopAction.handFull => 'Place or cancel the gear in hand first.',
      WorkshopAction.cannotSellCore => 'The power core cannot be sold.',
      WorkshopAction.locked => 'The workshop is locked during the wave.',
      WorkshopAction.nothingToUndo => 'Nothing to undo.',
      WorkshopAction.allHeld => 'Release a held offer to reroll.',
      WorkshopAction.noOffer ||
      WorkshopAction.nothingToPlace ||
      WorkshopAction.nothingSelected => null,
    };
  }

  void _workshopAction(WorkshopAction Function(WorkshopController) action) {
    final workshop = _workshop;
    if (workshop == null) return;
    _show(action(workshop));
    _refreshNetwork();
  }

  Widget _shopPanel() {
    final workshop = _workshop;
    if (workshop == null || !_canEdit) {
      return const SizedBox.shrink();
    }
    return _ShopPanel(
      workshop: workshop,
      notice: _notice,
      status: _selectedStatus(),
      onUndo: () => _workshopAction((w) => w.undo()),
      onRotate: () => _workshopAction((w) => w.rotateSelectedClockwise()),
      onBuy: (slot) => _workshopAction((w) => w.buy(slot)),
      onHold: (slot) => _workshopAction((w) => w.toggleHold(slot)),
      onReroll: () => _workshopAction((w) => w.reroll()),
      onCancel: () => _workshopAction((w) => w.cancelHand()),
      onSell: () => _workshopAction((w) => w.sellSelected()),
    );
  }

  void _moveHero(int delta) {
    final hero = _session.combat.combatants.firstWhere(
      (unit) => unit.id == _session.heroId,
    );
    final targetLane = (hero.lane + delta).clamp(0, 2).toInt();
    if (targetLane != hero.lane && _game.moveHeroToLane(targetLane)) {
      widget.progress.recordLaneCommand(
        rules:
            widget.content?.progressionContracts ??
            defaultProgressionContractRules,
      );
      unawaited(widget.onProgressSaved(widget.progress));
    }
    setState(() {});
  }

  void _startWave() {
    widget.progress.recordSetup(
      _network.nodes.values
          .where((node) => node.state == NetworkState.powered)
          .length,
      rules:
          widget.content?.progressionContracts ??
          defaultProgressionContractRules,
    );
    if (_session.phase == BattlePhase.intermission) {
      _workshop?.lock();
      _refreshNetwork();
      _notice = null;
      _checkpoint(atIntermission: false, waveIndex: _session.waveIndex + 1);
      if (_game.startWave()) setState(() {});
      return;
    }
    if (_session.phase != BattlePhase.preparation) return;
    final rules =
        widget.content?.progressionContracts ?? defaultProgressionContractRules;
    _poweredGearCountForMission = _network.nodes.values
        .where((node) => node.state == NetworkState.powered)
        .length;
    final weeklyRule = widget.progress.weeklyRuleFor(rules);
    final vanguardAllowed = weeklyRule?.effect != 'no_vanguard';
    _workshop?.lock();
    _refreshNetwork();
    final vanguard =
        vanguardAllowed &&
        _useVanguard &&
        widget.progress.consumeBooster(vanguardBoosterId);
    _usedVanguardThisMission = vanguard;
    final lanes = openingSoldierLanes(
      streakLevel: widget.progress.winStreak,
      vanguard: vanguard,
    );
    _deployOpeningSoldiers(lanes);
    _checkpoint(atIntermission: false, waveIndex: _session.waveIndex);
    unawaited(widget.onProgressSaved(widget.progress));
    if (_game.startWave()) setState(() {});
  }

  /// Opening soldiers chosen at wave 1 (streak and Vanguard). Kept so a
  /// restarted wave 1 redeploys exactly the same ones.
  List<int> _openingLanes = const [];

  void _deployOpeningSoldiers(List<int> lanes) {
    for (var i = 0; i < lanes.length; i++) {
      // Same stats as a Rivetguard Press soldier; IDs 90000+ are reserved for
      // opening reinforcements so they never collide with outputs or enemies.
      _session.combat.add(
        Combatant(
          id: 90000 + i,
          faction: CombatFaction.friendly,
          lane: lanes[i],
          positionMm: 0,
          health: 30,
          armor: 1,
          damage: 5,
          attackRangeMm: 250,
          movementMmPerTick: 40,
          attackIntervalTicks: 24,
        ),
      );
    }
    _openingLanes = List.unmodifiable(lanes);
    _openingSoldiers = lanes.length;
  }

  MissionSnapshot? _validResume(MissionSnapshot? r, SharedContent? content) {
    if (r == null || content == null || r.workshop == null) return null;
    if (r.levelIndex != widget.levelIndex ||
        r.levelId != campaignLevels[widget.levelIndex].id ||
        r.waveCount != _waves.length ||
        r.waveIndex < 0 ||
        r.waveIndex >= _waves.length) {
      return null;
    }
    final known = {for (final g in content.gears) g.id};
    if (r.board.any((n) => !known.contains(n.definitionId))) return null;
    return r;
  }

  void _applyResume(MissionSnapshot r) {
    _usedVanguardThisMission =
        r.usedVanguard || r.openingLanes.length > widget.progress.winStreak;
    _poweredGearCountForMission = r.poweredGearCount;
    final ok = _session.restoreCheckpoint(
      waveIndex: r.waveIndex,
      atIntermission: r.atIntermission,
      fortressHealth: r.fortressHealth,
      heroLane: r.heroLane,
      heroHealth: r.heroHealth,
      heroSp: r.heroSp,
      scrapReward: r.scrapReward,
    );
    if (!ok) {
      unawaited(widget.onCheckpoint?.call(null));
      return;
    }
    _openingLanes = List.unmodifiable(r.openingLanes);
    if (r.atIntermission) {
      _intermissionsHandled = r.waveIndex + 1;
      _notice = 'Mission resumed. Rebuild, then start wave ${r.waveIndex + 2}.';
      return;
    }
    // The app closed mid-wave: restart that wave with the same locked board,
    // paused so the player can get their bearings.
    _intermissionsHandled = r.waveIndex;
    _workshop?.lock();
    if (r.waveIndex == 0) _deployOpeningSoldiers(r.openingLanes);
    _session.start();
    _game.setSimulationPaused(true);
    _pauseMenuOpen = true;
  }

  /// Saves a wave-boundary checkpoint (never mid-wave).
  void _checkpoint({required bool atIntermission, required int waveIndex}) {
    final save = widget.onCheckpoint;
    if (save == null) return;
    final hero = _session.combat.combatants.firstWhere(
      (u) => u.id == _session.heroId,
    );
    unawaited(
      save(
        MissionSnapshot(
          levelId: campaignLevels[widget.levelIndex].id,
          levelIndex: widget.levelIndex,
          waveIndex: waveIndex,
          waveCount: _session.waves.length,
          atIntermission: atIntermission,
          fortressHealth: _session.combat.fortressHealth,
          heroLane: hero.lane,
          heroHealth: hero.health,
          heroSp: _session.heroSp,
          scrapReward: _session.scrapReward,
          openingLanes: _openingLanes,
          usedVanguard: _usedVanguardThisMission,
          poweredGearCount: _poweredGearCountForMission,
          board: [..._board.nodes],
          workshop: _workshop?.toJson(),
        ),
      ),
    );
  }

  Widget _loadout() => _LoadoutBar(
    streakLevel: widget.progress.winStreak,
    vanguardOwned: widget.progress.boosterCount(vanguardBoosterId),
    useVanguard: _useVanguard,
    vanguardAllowed:
        widget.progress
            .weeklyRuleFor(
              widget.content?.progressionContracts ??
                  defaultProgressionContractRules,
            )
            ?.effect !=
        'no_vanguard',
    deployedSoldiers: _openingSoldiers,
    isPreparation: _session.phase == BattlePhase.preparation,
    onToggleVanguard: (value) => setState(() => _useVanguard = value),
  );

  Future<void> _returnToRoute() async {
    await widget.onProgressSaved(widget.progress);
    if (mounted) Navigator.of(context).pop();
  }

  /// True once the first wave has started and until the mission ends.
  bool get _missionActive =>
      _session.phase == BattlePhase.combat ||
      _session.phase == BattlePhase.intermission;

  bool _pauseMenuOpen = false;
  bool _confirmAbandon = false;

  /// One game canvas for the whole mission: the key lets Flutter move it
  /// between the portrait and landscape layouts instead of rebuilding it.
  final _gameKey = GlobalKey();
  late final AppLifecycleListener _lifecycle;

  void _onAppHidden() {
    _game.onAppBackgrounded();
    if (_game.simulationPaused && mounted) {
      setState(() => _pauseMenuOpen = true);
    }
  }

  @override
  void dispose() {
    _lifecycle.dispose();
    super.dispose();
  }

  void _openPauseMenu() {
    if (!_missionActive) return;
    _game.setSimulationPaused(true);
    setState(() {
      _pauseMenuOpen = true;
      _confirmAbandon = false;
    });
  }

  void _resume() {
    _game.setSimulationPaused(false);
    setState(() {
      _pauseMenuOpen = false;
      _confirmAbandon = false;
    });
  }

  Future<void> _abandon() async {
    if (!_resultRecorded) {
      _resultRecorded = true;
      widget.progress.recordAbandon();
    }
    await widget.onCheckpoint?.call(null);
    await widget.onProgressSaved(widget.progress);
    if (mounted) Navigator.of(context).pop();
  }

  @override
  Widget build(BuildContext context) {
    // System Back during a started mission opens the pause menu instead of
    // silently leaving (which would dodge a defeat and keep the streak).
    return PopScope(
      canPop: !_missionActive,
      onPopInvokedWithResult: (didPop, _) {
        if (!didPop) _openPauseMenu();
      },
      child: _buildScaffold(),
    );
  }

  Widget _buildScaffold() {
    return Scaffold(
      body: SafeArea(
        child: LayoutBuilder(
          builder: (context, constraints) {
            final wide = constraints.maxWidth > constraints.maxHeight;
            return Padding(
              padding: const EdgeInsets.all(12),
              child: wide
                  ? _buildLandscape(
                      (constraints.maxWidth * 0.38)
                          .clamp(280.0, 380.0)
                          .toDouble(),
                    )
                  : _buildPortrait(),
            );
          },
        ),
      ),
    );
  }

  /// Status, shop, loadout and actions. Shared by both orientations and
  /// scrollable, so small or short screens never overflow.
  List<Widget> _controls() {
    final outputNodes = _board.nodes
        .where((node) => node.outputKind != GearOutputKind.none)
        .toList();
    final poweredOutputs = outputNodes
        .where((node) => _network.nodes[node.id]?.state == NetworkState.powered)
        .length;
    if (_pauseMenuOpen || _game.simulationPaused) {
      return [
        _PausePanel(
          confirmingAbandon: _confirmAbandon,
          onResume: _resume,
          onAbandon: () => setState(() => _confirmAbandon = true),
          onConfirmAbandon: _abandon,
          onCancelAbandon: () => setState(() => _confirmAbandon = false),
        ),
      ];
    }
    return [
      _StatusCard(
        onMenu: _missionActive ? _openPauseMenu : null,
        waveNumber: _session.waveIndex + 1,
        waveCount: _session.waves.length,
        poweredOutputs: poweredOutputs,
        outputCount: outputNodes.length,
        enemiesRemaining: _session.currentWaveEnemiesRemaining,
        enemiesDefeated: _session.currentWaveEnemiesDefeated,
        enemyCount: _session.currentWaveEnemyCount,
        phase: _session.phase,
        fortressHealth: _session.combat.fortressHealth,
        fortressMaxHealth: _session.combat.fortressMaxHealth,
      ),
      const SizedBox(height: 8),
      _shopPanel(),
      _loadout(),
    ];
  }

  /// Wave, lane and special controls stay pinned below the scrolling shop so
  /// START WAVE is never pushed off a short phone screen by the offer list.
  List<Widget> _pinnedActions() {
    if (_pauseMenuOpen || _game.simulationPaused) return const [];
    return [
      const SizedBox(height: 8),
      _Actions(
        onLaneDown: () => _moveHero(-1),
        onLaneUp: () => _moveHero(1),
        onStartWave: _startWave,
        canStartWave: _canEdit,
        isCombat: _session.phase == BattlePhase.combat,
        heroSp: _session.heroSp,
        spMax: _session.special.spMax,
        specialReady: _session.specialReady,
        recoverySeconds: (_session.heroRecoveryRemaining + 29) ~/ 30,
        onSpecial: () {
          if (_session.useHeroSpecial()) setState(() {});
        },
      ),
      if (_session.phase == BattlePhase.victory ||
          _session.phase == BattlePhase.defeat) ...[
        const SizedBox(height: 6),
        for (final (i, line) in (_resultGrantLines ?? const <String>[]).indexed)
          Text(
            line,
            key: ValueKey('result-grant-$i'),
            textAlign: TextAlign.center,
            style: const TextStyle(
              color: GbColors.amber,
              fontWeight: FontWeight.bold,
            ),
          ),
        const SizedBox(height: 6),
        OutlinedButton(
          onPressed: _returnToRoute,
          child: const Text('BACK TO ROUTE'),
        ),
      ],
    ];
  }

  Widget _buildPortrait() => Column(
    crossAxisAlignment: CrossAxisAlignment.stretch,
    children: [
      _Header(scrap: widget.progress.scrap),
      const SizedBox(height: 10),
      // The battlefield and board always keep at least ~55% of the height.
      Expanded(
        flex: 11,
        child: ClipRRect(
          borderRadius: BorderRadius.circular(18),
          child: GearboundGameWidget(key: _gameKey, game: _game),
        ),
      ),
      const SizedBox(height: 10),
      Flexible(
        flex: 9,
        child: Column(
          mainAxisSize: MainAxisSize.min,
          crossAxisAlignment: CrossAxisAlignment.stretch,
          children: [
            Flexible(
              child: SingleChildScrollView(
                child: Column(
                  crossAxisAlignment: CrossAxisAlignment.stretch,
                  children: _controls(),
                ),
              ),
            ),
            ..._pinnedActions(),
          ],
        ),
      ),
    ],
  );

  Widget _buildLandscape(double controlsWidth) => Row(
    crossAxisAlignment: CrossAxisAlignment.stretch,
    children: [
      Expanded(
        child: ClipRRect(
          borderRadius: BorderRadius.circular(18),
          child: GearboundGameWidget(key: _gameKey, game: _game),
        ),
      ),
      const SizedBox(width: 12),
      SizedBox(
        width: controlsWidth,
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.stretch,
          children: [
            _Header(compact: true, scrap: widget.progress.scrap),
            const SizedBox(height: 8),
            Expanded(
              child: SingleChildScrollView(
                child: Column(
                  crossAxisAlignment: CrossAxisAlignment.stretch,
                  children: _controls(),
                ),
              ),
            ),
            ..._pinnedActions(),
          ],
        ),
      ),
    ],
  );
}

class GearboundGameWidget extends StatelessWidget {
  const GearboundGameWidget({required this.game, super.key});
  final GearboundGame game;

  @override
  Widget build(BuildContext context) => GameWidget<GearboundGame>(game: game);
}

class _Header extends StatelessWidget {
  const _Header({required this.scrap, this.compact = false});
  final bool compact;
  final int scrap;

  @override
  Widget build(BuildContext context) => Row(
    children: [
      Container(
        width: 42,
        height: 42,
        decoration: BoxDecoration(
          color: GbColors.amber,
          borderRadius: BorderRadius.circular(13),
        ),
        child: const Icon(Icons.settings, color: GbColors.ink),
      ),
      const SizedBox(width: 10),
      Expanded(
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.start,
          children: [
            Text(
              compact ? 'GEARBOUND' : 'GEARBOUND: WASTELAND WARRIORS',
              maxLines: 1,
              overflow: TextOverflow.ellipsis,
              style: const TextStyle(
                color: GbColors.cream,
                fontWeight: FontWeight.w900,
                letterSpacing: 1.1,
              ),
            ),
            const Text(
              'Build the machine. Command the battle.',
              style: TextStyle(color: Colors.white60, fontSize: 12),
            ),
          ],
        ),
      ),
      const SizedBox(width: 8),
      const Icon(Icons.recycling, color: GbColors.amber, size: 18),
      const SizedBox(width: 4),
      Text('$scrap', style: const TextStyle(fontWeight: FontWeight.bold)),
    ],
  );
}

class _StatusCard extends StatelessWidget {
  const _StatusCard({
    required this.waveNumber,
    required this.waveCount,
    required this.poweredOutputs,
    required this.outputCount,
    required this.enemiesRemaining,
    required this.enemiesDefeated,
    required this.enemyCount,
    required this.phase,
    required this.fortressHealth,
    required this.fortressMaxHealth,
    this.onMenu,
  });
  final VoidCallback? onMenu;
  final int waveNumber;
  final int waveCount;
  final int poweredOutputs;
  final int outputCount;
  final int enemiesRemaining;
  final int enemiesDefeated;
  final int enemyCount;
  final BattlePhase phase;
  final int fortressHealth;
  final int fortressMaxHealth;

  @override
  Widget build(BuildContext context) => Container(
    padding: const EdgeInsets.symmetric(horizontal: 12, vertical: 10),
    decoration: BoxDecoration(
      color: GbColors.panel,
      borderRadius: BorderRadius.circular(16),
    ),
    child: Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        Row(
          children: [
            const Icon(Icons.bolt, color: GbColors.energyYellow, size: 18),
            const SizedBox(width: 7),
            Expanded(
              child: Text(
                'Wave $waveNumber/$waveCount · ${_phaseLabel(phase)}',
                key: const ValueKey('combat-wave-phase'),
                style: const TextStyle(
                  color: GbColors.cream,
                  fontWeight: FontWeight.w700,
                  letterSpacing: 0.4,
                ),
              ),
            ),
            Text(
              'OUTPUTS $poweredOutputs/$outputCount',
              key: const ValueKey('combat-output-status'),
              style: const TextStyle(
                color: GbColors.cream,
                fontSize: 10,
                fontWeight: FontWeight.w700,
              ),
            ),
            if (onMenu != null)
              IconButton(
                onPressed: onMenu,
                tooltip: 'Pause',
                visualDensity: VisualDensity.compact,
                icon: const Icon(Icons.pause_circle, color: GbColors.amber),
              ),
          ],
        ),
        const SizedBox(height: 5),
        _HudMeter(
          label: 'FORTRESS',
          valueLabel: '$fortressHealth/$fortressMaxHealth',
          value: fortressMaxHealth == 0
              ? 0
              : fortressHealth / fortressMaxHealth,
          color: GbColors.friendlyGreen,
          semanticsLabel: 'Fortress health',
          semanticsValue:
              '${fortressMaxHealth == 0 ? 0 : fortressHealth * 100 ~/ fortressMaxHealth}',
        ),
        const SizedBox(height: 3),
        _HudMeter(
          label: 'RAIDERS',
          valueLabel: '$enemiesDefeated/$enemyCount · $enemiesRemaining alive',
          value: enemyCount == 0 ? 0 : enemiesDefeated / enemyCount,
          color: GbColors.energyYellow,
          semanticsLabel: 'Wave progress',
          semanticsValue:
              '${enemyCount == 0 ? 0 : enemiesDefeated * 100 ~/ enemyCount}',
        ),
      ],
    ),
  );
}

class _HudMeter extends StatelessWidget {
  const _HudMeter({
    required this.label,
    required this.valueLabel,
    required this.value,
    required this.color,
    required this.semanticsLabel,
    required this.semanticsValue,
  });

  final String label;
  final String valueLabel;
  final double value;
  final Color color;
  final String semanticsLabel;
  final String semanticsValue;

  @override
  Widget build(BuildContext context) => Row(
    children: [
      SizedBox(
        width: 62,
        child: Text(
          label,
          key: ValueKey('combat-meter-${label.toLowerCase()}'),
          style: const TextStyle(
            color: Colors.white70,
            fontSize: 9,
            fontWeight: FontWeight.w800,
            letterSpacing: 0.7,
          ),
        ),
      ),
      const SizedBox(width: 5),
      Expanded(
        child: ClipRRect(
          borderRadius: BorderRadius.circular(3),
          child: LinearProgressIndicator(
            value: value.clamp(0, 1),
            minHeight: 7,
            color: color,
            backgroundColor: Colors.black38,
            semanticsLabel: semanticsLabel,
            semanticsValue: semanticsValue,
          ),
        ),
      ),
      const SizedBox(width: 7),
      Flexible(
        child: Text(
          valueLabel,
          key: ValueKey('combat-meter-${label.toLowerCase()}-value'),
          maxLines: 1,
          overflow: TextOverflow.ellipsis,
          textAlign: TextAlign.end,
          style: const TextStyle(
            color: GbColors.cream,
            fontSize: 10,
            fontWeight: FontWeight.w600,
          ),
        ),
      ),
    ],
  );
}

class _Actions extends StatelessWidget {
  const _Actions({
    required this.onLaneDown,
    required this.onLaneUp,
    required this.onStartWave,
    required this.canStartWave,
    required this.isCombat,
    required this.heroSp,
    required this.spMax,
    required this.specialReady,
    required this.onSpecial,
    this.recoverySeconds = 0,
  });

  /// Whole seconds until a knocked-out hero returns; 0 while the hero is up.
  final int recoverySeconds;
  final int heroSp;
  final int spMax;
  final bool specialReady;
  final VoidCallback onSpecial;
  final VoidCallback onLaneDown;
  final VoidCallback onLaneUp;
  final VoidCallback onStartWave;
  final bool canStartWave;
  final bool isCombat;

  @override
  Widget build(BuildContext context) => Column(
    mainAxisSize: MainAxisSize.min,
    children: [
      Row(
        children: [
          Expanded(
            child: FilledButton.icon(
              onPressed: canStartWave ? onStartWave : null,
              icon: const Icon(Icons.play_arrow),
              label: const Text('START WAVE'),
              style: FilledButton.styleFrom(
                minimumSize: const Size.fromHeight(46),
                backgroundColor: GbColors.amber,
                foregroundColor: GbColors.ink,
              ),
            ),
          ),
        ],
      ),
      if (isCombat) ...[
        const SizedBox(height: 6),
        if (recoverySeconds > 0)
          Padding(
            padding: const EdgeInsets.only(bottom: 4),
            child: Row(
              children: [
                const Icon(Icons.healing, size: 16, color: GbColors.amber),
                const SizedBox(width: 6),
                Expanded(
                  child: Text(
                    'Rivet is down: back at the fortress in ${recoverySeconds}s',
                    key: const ValueKey('hero-recovery'),
                    style: const TextStyle(color: GbColors.amber, fontSize: 12),
                  ),
                ),
              ],
            ),
          ),
        Row(
          children: [
            const Text(
              'SP',
              style: TextStyle(
                color: GbColors.cream,
                fontWeight: FontWeight.bold,
                fontSize: 11,
              ),
            ),
            const SizedBox(width: 6),
            Expanded(
              child: ClipRRect(
                borderRadius: BorderRadius.circular(4),
                child: LinearProgressIndicator(
                  value: spMax == 0 ? 0 : heroSp / spMax,
                  minHeight: 8,
                  color: specialReady
                      ? GbColors.amber
                      : const Color(0xFF6FB6C4),
                  backgroundColor: Colors.black26,
                  // Progress-bar semantics values must be numeric.
                  semanticsLabel: 'Special charge percent',
                  semanticsValue: '${spMax == 0 ? 0 : heroSp * 100 ~/ spMax}',
                ),
              ),
            ),
            const SizedBox(width: 8),
            FilledButton.icon(
              onPressed: specialReady ? onSpecial : null,
              icon: const Icon(Icons.bolt),
              label: const Text('WRENCH QUAKE'),
              style: FilledButton.styleFrom(
                minimumSize: const Size(48, 44),
                backgroundColor: GbColors.amber,
                foregroundColor: GbColors.ink,
              ),
            ),
          ],
        ),
        Row(
          mainAxisAlignment: MainAxisAlignment.center,
          children: [
            const Text(
              'COMMAND WAYFARER',
              style: TextStyle(
                color: Colors.white54,
                fontSize: 10,
                letterSpacing: 1,
              ),
            ),
            const SizedBox(width: 8),
            IconButton(
              onPressed: onLaneDown,
              tooltip: 'Move down one lane',
              visualDensity: VisualDensity.compact,
              icon: const Icon(
                Icons.keyboard_arrow_down,
                color: GbColors.cream,
              ),
            ),
            IconButton(
              onPressed: onLaneUp,
              tooltip: 'Move up one lane',
              visualDensity: VisualDensity.compact,
              icon: const Icon(Icons.keyboard_arrow_up, color: GbColors.cream),
            ),
          ],
        ),
      ],
    ],
  );
}

String _phaseLabel(BattlePhase phase) => switch (phase) {
  BattlePhase.preparation => 'PREP',
  BattlePhase.intermission => 'REBUILD',
  BattlePhase.combat => 'LIVE',
  BattlePhase.victory => 'CLEAR',
  BattlePhase.defeat => 'DEFEAT',
};

class _LoadoutBar extends StatelessWidget {
  const _LoadoutBar({
    required this.streakLevel,
    required this.vanguardOwned,
    required this.useVanguard,
    required this.vanguardAllowed,
    required this.deployedSoldiers,
    required this.isPreparation,
    required this.onToggleVanguard,
  });
  final int streakLevel;
  final int vanguardOwned;
  final bool useVanguard;
  final bool vanguardAllowed;
  final int deployedSoldiers;
  final bool isPreparation;
  final ValueChanged<bool> onToggleVanguard;

  @override
  Widget build(BuildContext context) => Container(
    padding: const EdgeInsets.symmetric(horizontal: 12, vertical: 4),
    decoration: BoxDecoration(
      color: GbColors.panel,
      borderRadius: BorderRadius.circular(14),
    ),
    child: Row(
      children: [
        const Icon(Icons.speed, color: GbColors.amber, size: 18),
        const SizedBox(width: 6),
        Expanded(
          child: Text(
            isPreparation
                ? 'Streak $streakLevel: +$streakLevel soldier${streakLevel == 1 ? '' : 's'} at start'
                : '$deployedSoldiers opening soldier${deployedSoldiers == 1 ? '' : 's'} deployed',
            style: const TextStyle(color: GbColors.cream, fontSize: 11),
          ),
        ),
        if (isPreparation) ...[
          Text(
            vanguardAllowed ? 'Vanguard ×$vanguardOwned' : 'WEEKLY LOCK',
            style: const TextStyle(color: Colors.white70, fontSize: 11),
          ),
          Switch(
            value: vanguardAllowed && useVanguard && vanguardOwned > 0,
            onChanged: vanguardAllowed && vanguardOwned > 0
                ? onToggleVanguard
                : null,
            activeThumbColor: GbColors.amber,
          ),
        ],
      ],
    ),
  );
}

class _ShopPanel extends StatelessWidget {
  const _ShopPanel({
    required this.workshop,
    required this.notice,
    required this.status,
    required this.onUndo,
    required this.onRotate,
    required this.onBuy,
    required this.onHold,
    required this.onReroll,
    required this.onCancel,
    required this.onSell,
  });

  final WorkshopController workshop;
  final String? notice;
  final String? status;
  final VoidCallback onUndo;
  final VoidCallback onRotate;
  final ValueChanged<int> onBuy;
  final ValueChanged<int> onHold;
  final VoidCallback onReroll;
  final VoidCallback onCancel;
  final VoidCallback onSell;

  @override
  Widget build(BuildContext context) {
    final hand = workshop.hand;
    final selected = workshop.selectedDefinition;
    final scrap = workshop.battleScrap;
    final hint = hand != null
        ? 'Placing ${hand.name}: tap or drag to an empty cell. Row sets the lane.'
        : selected != null
        ? '${selected.name} selected: drag to move, or onto an identical gear to merge.'
        : workshop.allHeld
        ? 'All offers held: release one to reroll.'
        : 'Buy a gear, then tap or drag it onto the board. Hold an offer to keep it through rerolls and waves.';
    return LayoutBuilder(
      builder: (context, constraints) {
        final stackOffers = constraints.maxWidth < 420;
        return Container(
          margin: const EdgeInsets.only(bottom: 8),
          padding: const EdgeInsets.all(10),
          decoration: BoxDecoration(
            color: GbColors.panel,
            borderRadius: BorderRadius.circular(16),
          ),
          child: Column(
            crossAxisAlignment: CrossAxisAlignment.stretch,
            children: [
              Row(
                children: [
                  const Icon(Icons.recycling, color: GbColors.amber, size: 18),
                  const SizedBox(width: 6),
                  Expanded(
                    child: Text(
                      '$scrap battle scrap',
                      maxLines: 1,
                      overflow: TextOverflow.ellipsis,
                      style: const TextStyle(
                        color: GbColors.cream,
                        fontWeight: FontWeight.bold,
                      ),
                    ),
                  ),
                  TextButton.icon(
                    onPressed:
                        hand == null &&
                            !workshop.allHeld &&
                            scrap >= workshop.rerollPrice
                        ? onReroll
                        : null,
                    icon: const Icon(Icons.refresh, size: 18),
                    label: Text('REROLL ${workshop.rerollPrice}'),
                  ),
                ],
              ),
              if (stackOffers)
                Column(
                  children: [
                    for (
                      var slot = 0;
                      slot < workshop.offers.length;
                      slot++
                    ) ...[
                      if (slot > 0) const SizedBox(height: 4),
                      _offerCard(slot, scrap, hand == null),
                    ],
                  ],
                )
              else
                Row(
                  children: [
                    for (
                      var slot = 0;
                      slot < workshop.offers.length;
                      slot++
                    ) ...[
                      if (slot > 0) const SizedBox(width: 6),
                      Expanded(child: _offerCard(slot, scrap, hand == null)),
                    ],
                  ],
                ),
              const SizedBox(height: 6),
              Text(
                notice ?? hint,
                style: TextStyle(
                  color: notice == null ? Colors.white60 : GbColors.amber,
                  fontSize: 11,
                ),
              ),
              if (status != null)
                Padding(
                  padding: const EdgeInsets.only(top: 2),
                  child: Text(
                    status!,
                    style: const TextStyle(color: GbColors.cream, fontSize: 11),
                  ),
                ),
              Wrap(
                alignment: WrapAlignment.end,
                spacing: 8,
                runSpacing: 0,
                children: [
                  TextButton.icon(
                    onPressed: workshop.canUndo ? onUndo : null,
                    icon: const Icon(Icons.undo, size: 18),
                    label: const Text('UNDO'),
                  ),
                  if (selected != null &&
                      workshop.selectedDefinition!.ports.length < 4)
                    TextButton.icon(
                      onPressed: onRotate,
                      icon: const Icon(Icons.rotate_right, size: 18),
                      label: const Text('ROTATE 90°'),
                    ),
                  if (hand != null || selected != null)
                    hand != null
                        ? TextButton(
                            onPressed: onCancel,
                            child: Text('CANCEL (+${hand.cost})'),
                          )
                        : TextButton(
                            onPressed: onSell,
                            child: Text(
                              'SELL (+${workshop.selectedSellValue})',
                            ),
                          ),
                ],
              ),
            ],
          ),
        );
      },
    );
  }

  Widget _offerCard(int slot, int scrap, bool handEmpty) {
    final id = workshop.offers[slot];
    if (id == null) {
      return const SizedBox(
        height: 58,
        child: Center(
          child: Text('SOLD', style: TextStyle(color: Colors.white24)),
        ),
      );
    }
    final gear = workshop.definitionFor(id);
    final affordable = gear.cost <= scrap;
    final held = workshop.held[slot];
    final buy = OutlinedButton(
      key: ValueKey('offer-$slot'),
      onPressed: handEmpty && affordable ? () => onBuy(slot) : null,
      style: OutlinedButton.styleFrom(
        minimumSize: const Size.fromHeight(58),
        padding: const EdgeInsets.symmetric(horizontal: 6, vertical: 6),
        foregroundColor: GbColors.cream,
        side: BorderSide(
          color: held
              ? GbColors.technologyCyan
              : affordable
              ? GbColors.amber
              : Colors.white24,
          width: held ? 2 : 1,
        ),
      ),
      child: Column(
        mainAxisSize: MainAxisSize.min,
        children: [
          Text(
            gear.name,
            maxLines: 1,
            overflow: TextOverflow.ellipsis,
            style: const TextStyle(fontSize: 11, fontWeight: FontWeight.bold),
          ),
          Text(
            '${gear.category} · ${gear.cost}',
            style: const TextStyle(fontSize: 10, color: Colors.white60),
          ),
        ],
      ),
    );
    // Held state is shown by the lock icon and label, not by color alone.
    return Row(
      children: [
        Expanded(child: buy),
        SizedBox(
          width: 40,
          height: 58,
          child: Tooltip(
            message: held ? 'Release ${gear.name}' : 'Hold ${gear.name}',
            child: InkWell(
              key: ValueKey('hold-$slot'),
              borderRadius: BorderRadius.circular(8),
              onTap: () => onHold(slot),
              child: Column(
                mainAxisAlignment: MainAxisAlignment.center,
                children: [
                  Icon(
                    held ? Icons.lock : Icons.lock_open,
                    size: 18,
                    color: held ? GbColors.technologyCyan : Colors.white54,
                  ),
                  Text(
                    held ? 'HELD' : 'HOLD',
                    style: TextStyle(
                      fontSize: 9,
                      fontWeight: FontWeight.bold,
                      color: held ? GbColors.technologyCyan : Colors.white54,
                    ),
                  ),
                ],
              ),
            ),
          ),
        ),
      ],
    );
  }
}

class _PausePanel extends StatelessWidget {
  const _PausePanel({
    required this.confirmingAbandon,
    required this.onResume,
    required this.onAbandon,
    required this.onConfirmAbandon,
    required this.onCancelAbandon,
  });

  final bool confirmingAbandon;
  final VoidCallback onResume;
  final VoidCallback onAbandon;
  final VoidCallback onConfirmAbandon;
  final VoidCallback onCancelAbandon;

  @override
  Widget build(BuildContext context) => Container(
    padding: const EdgeInsets.all(14),
    decoration: BoxDecoration(
      color: GbColors.panel,
      borderRadius: BorderRadius.circular(16),
      border: Border.all(color: GbColors.amber),
    ),
    child: Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: confirmingAbandon
          ? [
              const Text(
                'Abandon this mission?',
                style: TextStyle(
                  color: GbColors.cream,
                  fontWeight: FontWeight.w900,
                ),
              ),
              const SizedBox(height: 4),
              const Text(
                'Your Overclock Streak resets. Stars, scrap and boosters you already own are kept.',
                style: TextStyle(color: Colors.white70, fontSize: 12),
              ),
              const SizedBox(height: 10),
              OutlinedButton(
                onPressed: onConfirmAbandon,
                style: OutlinedButton.styleFrom(
                  minimumSize: const Size.fromHeight(46),
                  foregroundColor: const Color(0xFFE47A66),
                ),
                child: const Text('ABANDON MISSION'),
              ),
              const SizedBox(height: 6),
              FilledButton(
                onPressed: onCancelAbandon,
                style: FilledButton.styleFrom(
                  minimumSize: const Size.fromHeight(46),
                  backgroundColor: GbColors.amber,
                  foregroundColor: GbColors.ink,
                ),
                child: const Text('KEEP PLAYING'),
              ),
            ]
          : [
              const Text(
                'PAUSED',
                textAlign: TextAlign.center,
                style: TextStyle(
                  color: GbColors.cream,
                  fontWeight: FontWeight.w900,
                  letterSpacing: 2,
                ),
              ),
              const SizedBox(height: 10),
              FilledButton.icon(
                onPressed: onResume,
                icon: const Icon(Icons.play_arrow),
                label: const Text('RESUME'),
                style: FilledButton.styleFrom(
                  minimumSize: const Size.fromHeight(46),
                  backgroundColor: GbColors.amber,
                  foregroundColor: GbColors.ink,
                ),
              ),
              const SizedBox(height: 6),
              OutlinedButton(
                onPressed: onAbandon,
                style: OutlinedButton.styleFrom(
                  minimumSize: const Size.fromHeight(46),
                  foregroundColor: GbColors.cream,
                ),
                child: const Text('ABANDON MISSION…'),
              ),
            ],
    ),
  );
}
