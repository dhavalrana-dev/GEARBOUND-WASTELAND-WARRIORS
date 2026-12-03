import 'dart:math' as math;
import 'dart:ui' as ui;

import 'package:flame/components.dart';
import 'package:flame/cache.dart';
import 'package:flame/events.dart';
import 'package:flame/game.dart';
import 'package:flutter/material.dart' show Color;

import '../combat/battle_session.dart';
import '../combat/combat_simulation.dart';
import '../mechanical/gear_network.dart';

class CombatCallout {
  CombatCallout({required this.targetId, required this.text});

  final int targetId;
  final String text;
  double _ageSeconds = 0;
  static const lifetimeSeconds = 0.9;
  double get progress => (_ageSeconds / lifetimeSeconds).clamp(0, 1);
  void advance(double dt) => _ageSeconds += dt;
}

class CombatEffectFlash {
  CombatEffectFlash({
    required this.kind,
    required this.lane,
    required this.positionMm,
  });

  final String kind;
  final int lane;
  final int positionMm;
  double ageSeconds = 0;
  static const lifetimeSeconds = 0.3;
  double get progress => (ageSeconds / lifetimeSeconds).clamp(0, 1);
}

class GearboundGame extends FlameGame {
  GearboundGame(this.session, {this.reviewArtwork = false});
  final bool reviewArtwork;
  static final _art = Images(prefix: 'assets/review_only/art_benchmarks/');
  final Map<String, ui.Image> _reviewImages = {};
  ui.Image? _windupStrip;

  final BattleSession session;
  WorkshopBoardView? _view;
  double _simulationRemainder = 0;
  double _uiNotifyRemainder = 0;
  BattlePhase _lastNotifiedPhase = BattlePhase.preparation;
  void Function()? onSessionChanged;
  final List<CombatCallout> _combatCallouts = [];
  Iterable<CombatCallout> get combatCallouts => _combatCallouts;
  final List<CombatEffectFlash> _combatEffects = [];

  /// Most simulated time one frame may catch up. Longer stalls (debugger,
  /// slow device) are dropped instead of fast-forwarding dozens of ticks.
  static const maxCatchUpSeconds = 0.25;

  /// Gameplay pause, separate from Flame's engine pause: the battlefield
  /// still renders, but the simulation does not advance. Only the player
  /// resumes it; returning from the background never resumes on its own.
  bool get simulationPaused => _simulationPaused;
  bool _simulationPaused = false;

  void setSimulationPaused(bool value) {
    if (_simulationPaused == value) return;
    _simulationPaused = value;
    if (value) _simulationRemainder = 0;
    onSessionChanged?.call();
  }

  /// Called by the screen when the app leaves the foreground. (Flame's own
  /// `lifecycleStateChange` also fires when its widget is disposed, for
  /// example on rotation, so it is not used for gameplay pausing.)
  void onAppBackgrounded() {
    if (session.phase == BattlePhase.combat) setSimulationPaused(true);
  }

  /// Board cell tapped during preparation (cell coordinates, not pixels).
  void Function(int x, int y)? onCellTap;
  ({int x, int y})? Function()? selectedCell;
  bool Function()? isPlacing;

  /// Drag on the board: start returns false to refuse (empty cell, core).
  bool Function(int x, int y)? onDragStartCell;
  void Function(int x, int y)? onDropCell;
  void Function()? onDragCancelled;

  /// Target-cell feedback while dragging: null = no preview, otherwise
  /// (valid, powered).
  ({bool valid, bool powered})? Function(int x, int y)? previewCell;

  @override
  Color backgroundColor() => const Color(0xFF202A30);

  @override
  Future<void> onLoad() async {
    await super.onLoad();
    if (reviewArtwork) {
      _windupStrip = await _art.load('fx_boss_warning_v001.png');
      for (final effect in [
        'melee_hit',
        'unit_deploy',
        'projectile_impact',
        'enemy_defeat',
      ]) {
        _reviewImages[effect] = await _art.load('fx_${effect}_v001.png');
      }
      for (final pose in ['idle', 'run', 'attack']) {
        _reviewImages['rivet_$pose'] = await _art.load('rivet/$pose.png');
      }
      for (final character in [
        'rivetguard',
        'raider_basic',
        'raider_bruiser',
        'scrapmaw',
      ]) {
        _reviewImages['character_$character'] = await _art.load(
          'characters/$character.png',
        );
      }
      for (final layer in [
        'sky',
        'distant_silhouettes',
        'far_architecture',
        'mid_background',
        'near_background',
        'gameplay_ground',
        'foreground',
        'water_tank',
        'signpost',
        'generator_husk',
        'pipe_cluster',
        'scrap_pile_b',
        'rock_a',
      ]) {
        _reviewImages['copperwash_$layer'] = await _art.load(
          'copperwash/$layer.webp',
        );
      }
      for (final id in [
        'core.wayfarer',
        'drive.coupler',
        'boost.ratchet',
        'unit.rivetguard',
        'turret.spark',
      ]) {
        for (var tier = 1; tier <= 3; tier++) {
          final key = '${id}_t0$tier';
          _reviewImages[key] = await _art.load('gears/${key}_v001.png');
        }
      }
      for (final state in ['powered', 'unpowered', 'jammed', 'conflicted']) {
        _reviewImages[state] = await _art.load(
          'gears/overlay_${state}_v001.png',
        );
      }
    }
    _view = WorkshopBoardView(session, this);
    await world.add(_view!);
  }

  @override
  void onGameResize(Vector2 size) {
    super.onGameResize(size);
    _view?.resizeTo(size);
  }

  @override
  void update(double dt) {
    super.update(dt);
    for (final callout in _combatCallouts) {
      callout.advance(dt);
    }
    for (final effect in _combatEffects) {
      effect.ageSeconds += dt;
    }
    _combatCallouts.removeWhere((callout) => callout.progress >= 1);
    _combatEffects.removeWhere((effect) => effect.progress >= 1);
    if (session.phase == BattlePhase.combat && !_simulationPaused) {
      _simulationRemainder += dt;
      if (_simulationRemainder > maxCatchUpSeconds) {
        _simulationRemainder = maxCatchUpSeconds;
      }
      const step = 1 / 30;
      while (_simulationRemainder >= step &&
          session.phase == BattlePhase.combat) {
        final entitiesBeforeTick = {
          for (final unit in session.combat.combatants)
            unit.id: (unit.health, unit.lane, unit.positionMm),
        };
        final projectilesBeforeTick = {
          for (final projectile in session.combat.projectiles)
            projectile.id: projectile,
        };
        session.tick();
        final projectilesAfterTick = {
          for (final projectile in session.combat.projectiles) projectile.id,
        };
        for (final projectile in projectilesBeforeTick.values) {
          if (!projectilesAfterTick.contains(projectile.id) &&
              projectile.positionMm + projectile.speedMmPerTick <
                  session.combat.worldLengthMm) {
            _addCombatEffect(
              'projectile_impact',
              projectile.lane,
              projectile.positionMm + projectile.speedMmPerTick,
            );
          }
        }
        for (final unit in session.combat.combatants) {
          final before = entitiesBeforeTick[unit.id];
          if (before == null) {
            _addCombatEffect('unit_deploy', unit.lane, unit.positionMm);
          } else if (unit.health < before.$1) {
            final kind = unit.isAlive ? 'melee_hit' : 'enemy_defeat';
            _addCombatEffect(kind, unit.lane, unit.positionMm);
          }
        }
        for (final hit in session.combat.lastCriticalHits) {
          _combatCallouts.add(
            CombatCallout(
              targetId: hit.targetId,
              text: 'CRIT ×${session.combat.rules.criticalDamageMultiplier}',
            ),
          );
        }
        if (_combatCallouts.length > 12) {
          _combatCallouts.removeRange(0, _combatCallouts.length - 12);
        }
        _simulationRemainder -= step;
      }
    }
    _uiNotifyRemainder += dt;
    if (session.phase != _lastNotifiedPhase || _uiNotifyRemainder >= 0.25) {
      _lastNotifiedPhase = session.phase;
      _uiNotifyRemainder = 0;
      onSessionChanged?.call();
    }
  }

  void _addCombatEffect(String kind, int lane, int positionMm) {
    if (!reviewArtwork) return;
    _combatEffects.add(
      CombatEffectFlash(kind: kind, lane: lane, positionMm: positionMm),
    );
    if (_combatEffects.length > 24) {
      _combatEffects.removeRange(0, _combatEffects.length - 24);
    }
  }

  void refreshNetwork() {
    session.refreshNetwork();
  }

  bool startWave() => session.start();

  bool moveHeroToLane(int lane) => session.moveHeroToLane(lane);
}

class WorkshopBoardView extends PositionComponent
    with TapCallbacks, DragCallbacks {
  WorkshopBoardView(this.session, [this.game])
    : super(
        size: Vector2.zero(),
        anchor: Anchor.center,
        position: Vector2.zero(),
      );

  final BattleSession session;
  final GearboundGame? game;
  GearBoard get board => session.board;
  GearNetworkResult get network => session.network;
  bool _portrait = false;
  double _cell = 36;
  double _gridLeft = 0;
  double _gridTop = 0;

  /// Compact labels drawn on each output gear in both board orientations.
  String? outputRateLabel(GearNode node) {
    if (node.outputKind == GearOutputKind.none) return null;
    final interval = network.nodes[node.id]?.effectiveIntervalTicks ?? 0;
    final rate = interval <= 0 ? '--' : (30 / interval).toStringAsFixed(2);
    return 'T${node.tier}  $rate/s';
  }

  String outputLaneLabel(GearNode node) => 'L${node.targetLane + 1}';

  void resizeTo(Vector2 canvasSize) {
    size = canvasSize;
    _portrait = canvasSize.y > canvasSize.x;
    if (_portrait) {
      _cell = math.min((canvasSize.x - 36) / 5, (canvasSize.y * 0.46 - 38) / 5);
      _gridLeft = (canvasSize.x - _cell * 5) / 2;
      _gridTop = canvasSize.y - _cell * 5 - 22;
    } else {
      _cell = math.min((canvasSize.y - 110) / 5, canvasSize.x * 0.08);
      _gridLeft = 24;
      _gridTop = (canvasSize.y - _cell * 5) / 2 + 18;
    }
    _cell = math.max(20, _cell);
  }

  @override
  void onGameResize(Vector2 size) {
    super.onGameResize(size);
    resizeTo(size);
  }

  /// Maps a point in this component's local space to a board cell.
  ({int x, int y})? cellAt(Vector2 local) {
    final x = ((local.x - _gridLeft) / _cell).floor();
    final y = ((local.y - _gridTop) / _cell).floor();
    if (x < 0 || y < 0 || x >= board.width || y >= board.height) return null;
    return (x: x, y: y);
  }

  @override
  void onTapUp(TapUpEvent event) {
    final cell = cellAt(event.localPosition);
    if (cell != null) game?.onCellTap?.call(cell.x, cell.y);
  }

  /// Pointer position of an accepted drag, in local coordinates.
  Vector2? dragPosition;

  @override
  void onDragStart(DragStartEvent event) {
    super.onDragStart(event);
    final cell = cellAt(event.localPosition);
    final accepted =
        cell != null && (game?.onDragStartCell?.call(cell.x, cell.y) ?? false);
    dragPosition = accepted ? event.localPosition.clone() : null;
  }

  @override
  void onDragUpdate(DragUpdateEvent event) {
    super.onDragUpdate(event);
    // Accumulate deltas from the drag-start point. In Flame 1.38,
    // `localEndPosition` adds the delta to a position that already includes it,
    // so it runs ahead of the finger (found by the pointer-drag widget test).
    dragPosition?.add(event.localDelta);
  }

  @override
  void onDragEnd(DragEndEvent event) {
    super.onDragEnd(event);
    final position = dragPosition;
    dragPosition = null;
    if (position == null) return;
    final cell = cellAt(position);
    if (cell == null) {
      game?.onDragCancelled?.call();
    } else {
      game?.onDropCell?.call(cell.x, cell.y);
    }
  }

  @override
  void onDragCancel(DragCancelEvent event) {
    super.onDragCancel(event);
    if (dragPosition != null) game?.onDragCancelled?.call();
    dragPosition = null;
  }

  @override
  void render(ui.Canvas canvas) {
    canvas.drawRect(
      ui.Rect.fromLTWH(0, 0, size.x, size.y),
      ui.Paint()..color = const ui.Color(0xFF263238),
    );
    _drawHeader(canvas);
    _drawBoard(canvas);
    _drawBattlefield(canvas);
  }

  void _drawHeader(ui.Canvas canvas) {
    final titleSize = _portrait ? 18.0 : 22.0;
    canvas.drawParagraph(
      _paragraph(
        'WAYFARER // POWER DECK',
        titleSize,
        0xFFFFE8C8,
        bold: true,
        width: size.x - 48,
      ),
      const ui.Offset(24, 18),
    );
    canvas.drawParagraph(
      _paragraph('GEAR LINK STATUS', 10, 0xFF8EAAA9, bold: true),
      const ui.Offset(26, 52),
    );
    final scrap = ui.Paint()..color = const ui.Color(0xFFFFA84A);
    canvas.drawCircle(ui.Offset(size.x - 72, 32), 6, scrap);
    canvas.drawCircle(ui.Offset(size.x - 52, 32), 6, scrap);
    canvas.drawCircle(ui.Offset(size.x - 32, 32), 6, scrap);
  }

  void _drawBoard(ui.Canvas canvas) {
    final cellPaint = ui.Paint()..color = const ui.Color(0xFF33434A);
    final gridPaint = ui.Paint()
      ..color = const ui.Color(0xFF53636A)
      ..style = ui.PaintingStyle.stroke
      ..strokeWidth = 1.2;
    final coreGlow = ui.Paint()..color = const ui.Color(0x44FFC05B);
    for (var y = 0; y < board.height; y++) {
      for (var x = 0; x < board.width; x++) {
        final rect = ui.Rect.fromLTWH(
          _gridLeft + x * _cell,
          _gridTop + y * _cell,
          _cell - 3,
          _cell - 3,
        );
        canvas.drawRRect(
          ui.RRect.fromRectAndRadius(rect, const ui.Radius.circular(7)),
          cellPaint,
        );
        canvas.drawRRect(
          ui.RRect.fromRectAndRadius(rect, const ui.Radius.circular(7)),
          gridPaint,
        );
        final node = board.at(x, y);
        final selected = game?.selectedCell?.call();
        final placing = game?.isPlacing?.call() ?? false;
        if ((selected != null && selected.x == x && selected.y == y) ||
            (placing && node == null)) {
          canvas.drawRRect(
            ui.RRect.fromRectAndRadius(rect, const ui.Radius.circular(7)),
            ui.Paint()
              ..color = placing
                  ? const ui.Color(0x669CDD74)
                  : const ui.Color(0xFFFFC05B)
              ..style = placing
                  ? ui.PaintingStyle.fill
                  : ui.PaintingStyle.stroke
              ..strokeWidth = 3,
          );
        }
        if (node == null) continue;
        final result = network.nodes[node.id];
        final center = rect.center;
        final art = game?._reviewImages['${node.definitionId}_t0${node.tier}'];
        if (art != null) {
          canvas.save();
          canvas.translate(center.dx, center.dy);
          canvas.rotate(node.rotationQuarterTurns * math.pi / 2);
          _drawImage(canvas, art, rect.shift(-center));
          canvas.restore();
          final overlay = game?._reviewImages[result?.state.name];
          if (overlay != null) _drawImage(canvas, overlay, rect);
        } else {
          final gearColor = switch (node.kind) {
            GearKind.core => const ui.Color(0xFFFFB447),
            GearKind.transmission => const ui.Color(0xFFB7C2C3),
            GearKind.booster => const ui.Color(0xFF9CDD74),
            GearKind.output => const ui.Color(0xFF65C5D9),
          };
          if (node.kind == GearKind.core) {
            canvas.drawCircle(center, _cell * 0.42, coreGlow);
          }
          canvas.drawCircle(
            center,
            _cell * 0.33,
            ui.Paint()..color = gearColor,
          );
          canvas.drawCircle(
            center,
            _cell * 0.11,
            ui.Paint()..color = const ui.Color(0xFF263238),
          );
          for (var tooth = 0; tooth < 4; tooth++) {
            final angle = (tooth + node.rotationQuarterTurns) * math.pi / 2;
            final start =
                center +
                ui.Offset(
                  math.cos(angle) * _cell * 0.17,
                  math.sin(angle) * _cell * 0.17,
                );
            final end =
                center +
                ui.Offset(
                  math.cos(angle) * _cell * 0.28,
                  math.sin(angle) * _cell * 0.28,
                );
            canvas.drawLine(
              start,
              end,
              ui.Paint()
                ..color = const ui.Color(0xFF263238)
                ..strokeWidth = _cell * 0.07,
            );
          }
        }
        final indicator = result?.state == NetworkState.powered
            ? const ui.Color(0xFF9CDD74)
            : result?.state == NetworkState.unpowered
            ? const ui.Color(0xFFE47A66)
            : const ui.Color(0xFFE9BA64);
        if (node.outputKind != GearOutputKind.none) {
          _drawOutputLabels(canvas, rect, node);
        } else if (node.tier > 1) {
          canvas.drawParagraph(
            _paragraph('T${node.tier}', 9, 0xFFFFE8C8, bold: true),
            ui.Offset(rect.left + 3, rect.bottom - 13),
          );
        }
        canvas.drawCircle(
          center.translate(_cell * 0.27, -_cell * 0.27),
          math.max(2, _cell * 0.06),
          ui.Paint()..color = indicator,
        );
      }
    }
    final connected = ui.Paint()
      ..color = const ui.Color(0xFF8DD5A6)
      ..strokeWidth = math.max(2.5, _cell * 0.08)
      ..strokeCap = ui.StrokeCap.round;
    for (final (aId, bId) in network.edges) {
      final a = board.nodes.firstWhere((node) => node.id == aId);
      final b = board.nodes.firstWhere((node) => node.id == bId);
      if (network.nodes[aId]?.state != NetworkState.powered) continue;
      final ac = ui.Offset(
        _gridLeft + a.x * _cell + (_cell - 3) / 2,
        _gridTop + a.y * _cell + (_cell - 3) / 2,
      );
      final bc = ui.Offset(
        _gridLeft + b.x * _cell + (_cell - 3) / 2,
        _gridTop + b.y * _cell + (_cell - 3) / 2,
      );
      canvas.drawLine(ac, bc, connected);
    }
    _drawDragFeedback(canvas);
    final labelTop = _gridTop + _cell * 5 + 3;
    canvas.drawParagraph(
      _paragraph('5 × 5 MECHANICAL GRID', 9, 0xFF8EAAA9, bold: true),
      ui.Offset(_gridLeft, labelTop),
    );
  }

  void _drawOutputLabels(ui.Canvas canvas, ui.Rect rect, GearNode node) {
    final chipHeight = math.max(11.0, _cell * 0.18);
    final laneWidth = math.max(12.0, math.min(20.0, _cell * 0.3));
    // Keep the short production rate in its own chip. The tier has a separate
    // badge so both values remain readable inside phone-sized grid cells.
    final rateLabel = outputRateLabel(node)!
        .replaceFirst(RegExp(r'^T\d+\s+'), '');
    final rateRect = ui.Rect.fromLTWH(
      rect.left + 2,
      rect.bottom - chipHeight - 1,
      rect.width - 4,
      chipHeight,
    );
    canvas.drawRRect(
      ui.RRect.fromRectAndRadius(rateRect, const ui.Radius.circular(4)),
      ui.Paint()..color = const ui.Color(0xDD182126),
    );
    canvas.drawParagraph(
      _paragraph(
        rateLabel,
        math.max(6.0, math.min(8.0, _cell * 0.18)),
        0xFFFFE8C8,
        bold: true,
        width: rateRect.width - 4,
      ),
      ui.Offset(rateRect.left + 2, rateRect.top + 1),
    );

    final laneRect = ui.Rect.fromLTWH(
      rect.left + 2,
      rect.top + 2,
      laneWidth,
      chipHeight,
    );
    canvas.drawRRect(
      ui.RRect.fromRectAndRadius(laneRect, const ui.Radius.circular(4)),
      ui.Paint()..color = const ui.Color(0xDD182126),
    );
    canvas.drawParagraph(
      _paragraph(
        outputLaneLabel(node),
        math.max(7.0, _cell * 0.12),
        0xFFB3E1D7,
        bold: true,
        width: laneRect.width - 2,
      ),
      ui.Offset(laneRect.left + 1, laneRect.top + 1),
    );

    final tierRect = ui.Rect.fromLTWH(
      rect.right - laneWidth - 2,
      rect.top + 2,
      laneWidth,
      chipHeight,
    );
    canvas.drawRRect(
      ui.RRect.fromRectAndRadius(tierRect, const ui.Radius.circular(4)),
      ui.Paint()..color = const ui.Color(0xDD182126),
    );
    canvas.drawParagraph(
      _paragraph(
        'T${node.tier}',
        math.max(5.5, math.min(7.0, _cell * 0.16)),
        0xFFFFE8C8,
        bold: true,
        width: tierRect.width - 2,
      ),
      ui.Offset(tierRect.left + 1, tierRect.top + 1),
    );
  }

  /// Wind-up warning: a zone covering the attacker's reach in its lane that
  /// grows more opaque as the hit approaches, outlined and marked with "!" so
  /// it does not rely on color alone.
  void _drawTelegraph(
    ui.Canvas canvas,
    Combatant unit,
    double x,
    double laneY,
    double battleWidth,
    double radius,
  ) {
    final reach =
        battleWidth * unit.attackRangeMm / session.combat.worldLengthMm;
    final towardFortress = unit.faction == CombatFaction.enemy;
    final zone = ui.Rect.fromLTRB(
      towardFortress ? x - reach : x,
      laneY - radius * 2.2,
      towardFortress ? x : x + reach,
      laneY + radius * 0.4,
    );
    final progress = 1 - unit.windupRemaining / unit.windupTicks;
    final alpha = (0x30 + (0x90 * progress)).round().clamp(0, 0xFF);
    canvas.drawRRect(
      ui.RRect.fromRectAndRadius(zone, const ui.Radius.circular(4)),
      ui.Paint()..color = ui.Color.fromARGB(alpha, 0xE4, 0x4A, 0x3C),
    );
    canvas.drawRRect(
      ui.RRect.fromRectAndRadius(zone, const ui.Radius.circular(4)),
      ui.Paint()
        ..color = const ui.Color(0xFFFF8A6B)
        ..style = ui.PaintingStyle.stroke
        ..strokeWidth = 1.5,
    );
    final strip = game?._windupStrip;
    if (strip != null && towardFortress && unit.cleave) {
      final frameWidth = strip.width / 3;
      final frame =
          ((unit.windupTicks - unit.windupRemaining) * 3 ~/ unit.windupTicks)
              .clamp(0, 2);
      final side = radius * 4;
      canvas.drawImageRect(
        strip,
        ui.Rect.fromLTWH(
          frame * frameWidth,
          0,
          frameWidth,
          strip.height.toDouble(),
        ),
        ui.Rect.fromCenter(
          center: ui.Offset(x, laneY - radius * 3.5),
          width: side,
          height: side,
        ),
        ui.Paint()..filterQuality = ui.FilterQuality.low,
      );
      return;
    }
    canvas.drawParagraph(
      _paragraph('!', radius * 1.6, 0xFFFFE8C8, bold: true),
      ui.Offset(x - radius * 0.3, laneY - radius * 4.2),
    );
  }

  void _drawDragFeedback(ui.Canvas canvas) {
    final position = dragPosition;
    if (position == null) return;
    final cell = cellAt(position);
    if (cell != null) {
      final preview = game?.previewCell?.call(cell.x, cell.y);
      if (preview != null) {
        final color = !preview.valid
            ? const ui.Color(0x99E47A66)
            : preview.powered
            ? const ui.Color(0x889CDD74)
            : const ui.Color(0x88E9BA64);
        canvas.drawRRect(
          ui.RRect.fromRectAndRadius(
            ui.Rect.fromLTWH(
              _gridLeft + cell.x * _cell,
              _gridTop + cell.y * _cell,
              _cell - 3,
              _cell - 3,
            ),
            const ui.Radius.circular(7),
          ),
          ui.Paint()..color = color,
        );
      }
    }
    // Ghost gear under the finger.
    canvas.drawCircle(
      position.toOffset(),
      _cell * 0.33,
      ui.Paint()..color = const ui.Color(0xAAFFE8C8),
    );
  }

  void _drawImage(ui.Canvas canvas, ui.Image image, ui.Rect destination) {
    canvas.drawImageRect(
      image,
      ui.Rect.fromLTWH(0, 0, image.width.toDouble(), image.height.toDouble()),
      destination,
      ui.Paint()..filterQuality = ui.FilterQuality.low,
    );
  }

  void _drawBattlefield(ui.Canvas canvas) {
    late final ui.Rect panelRect;
    late final double laneTop;
    late final double laneSpacing;
    if (_portrait) {
      final panelTop = 78.0;
      final panelHeight = size.y * 0.34;
      panelRect = ui.Rect.fromLTWH(18, panelTop, size.x - 36, panelHeight);
      laneTop = panelTop + panelHeight * 0.33;
      laneSpacing = panelHeight * 0.23;
    } else {
      final panelLeft = _gridLeft + _cell * 5 + 28;
      panelRect = ui.Rect.fromLTWH(
        panelLeft,
        78,
        size.x - panelLeft - 18,
        size.y - 98,
      );
      laneTop = panelRect.top + 74;
      laneSpacing = (panelRect.height - 112) / 2;
    }
    canvas.drawRRect(
      ui.RRect.fromRectAndRadius(panelRect, const ui.Radius.circular(16)),
      ui.Paint()..color = const ui.Color(0xFF1D262B),
    );
    final reviewImages = game?._reviewImages;
    if (game?.reviewArtwork == true &&
        reviewImages != null &&
        !panelRect.isEmpty) {
      canvas.save();
      canvas.clipRRect(
        ui.RRect.fromRectAndRadius(panelRect, const ui.Radius.circular(16)),
      );
      for (final layer in const [
        'sky',
        'distant_silhouettes',
        'far_architecture',
        'mid_background',
        'near_background',
        'gameplay_ground',
      ]) {
        final image = reviewImages['copperwash_$layer'];
        if (image != null) _drawImage(canvas, image, panelRect);
      }
      for (final (name, x, baseline, width) in const [
        ('water_tank', .03, .57, .11),
        ('signpost', .84, .61, .075),
        ('generator_husk', .71, .66, .09),
        ('pipe_cluster', .16, .79, .085),
        ('scrap_pile_b', .85, .91, .11),
        ('rock_a', .04, .94, .13),
      ]) {
        final image = reviewImages['copperwash_$name'];
        if (image == null) continue;
        final propWidth = panelRect.width * width;
        final propHeight = propWidth * image.height / image.width;
        final baselineY = panelRect.top + panelRect.height * baseline;
        _drawImage(
          canvas,
          image,
          ui.Rect.fromLTWH(
            panelRect.left + panelRect.width * x,
            baselineY - propHeight,
            propWidth,
            propHeight,
          ),
        );
      }
      final foreground = reviewImages['copperwash_foreground'];
      if (foreground != null) _drawImage(canvas, foreground, panelRect);
      canvas.drawRect(
        panelRect,
        ui.Paint()..color = const ui.Color(0x66000000),
      );
      canvas.restore();
    }
    canvas.drawParagraph(
      _paragraph(
        'COPPERWASH PASS',
        12,
        0xFFFFE8C8,
        bold: true,
        width: panelRect.width - 24,
      ),
      ui.Offset(panelRect.left + 16, panelRect.top + 12),
    );
    final laneLine = ui.Paint()
      ..color = const ui.Color(0xFF40525A)
      ..strokeWidth = 2;
    for (var lane = 0; lane < 3; lane++) {
      final y = laneTop + lane * laneSpacing;
      final left = panelRect.left + 14;
      final right = panelRect.right - 14;
      canvas.drawLine(ui.Offset(left, y), ui.Offset(right, y), laneLine);
      canvas.drawRRect(
        ui.RRect.fromRectAndRadius(
          ui.Rect.fromLTWH(left - 1, y - 18, 8, 36),
          const ui.Radius.circular(3),
        ),
        ui.Paint()..color = const ui.Color(0xFF4AABB3),
      );
      canvas.drawRRect(
        ui.RRect.fromRectAndRadius(
          ui.Rect.fromLTWH(right - 7, y - 18, 8, 36),
          const ui.Radius.circular(3),
        ),
        ui.Paint()..color = const ui.Color(0xFFD16A50),
      );
    }
    final battleWidth = panelRect.width - 32;
    final radius = math.max(6.0, math.min(12.0, laneSpacing * 0.16));
    // Turret projectiles: short bright streaks travelling toward the enemy.
    for (final shot in session.combat.projectiles) {
      final px =
          panelRect.left +
          16 +
          battleWidth *
              (shot.positionMm / session.combat.worldLengthMm).clamp(0.0, 1.0);
      final py = laneTop + shot.lane * laneSpacing - radius;
      canvas.drawLine(
        ui.Offset(px - radius * 1.4, py),
        ui.Offset(px, py),
        ui.Paint()
          ..color = const ui.Color(0xFFF4BF4F)
          ..strokeWidth = math.max(2.0, radius * 0.35)
          ..strokeCap = ui.StrokeCap.round,
      );
    }
    for (final unit in session.combat.combatants.where(
      (unit) => unit.isAlive,
    )) {
      final progress = (unit.positionMm / session.combat.worldLengthMm).clamp(
        0.0,
        1.0,
      );
      final x = panelRect.left + 16 + battleWidth * progress;
      final y = laneTop + unit.lane * laneSpacing - radius;
      final isHero = unit.id == session.heroId;
      if (unit.windupRemaining > 0 && unit.windupTicks > 0) {
        _drawTelegraph(
          canvas,
          unit,
          x,
          laneTop + unit.lane * laneSpacing,
          battleWidth,
          radius,
        );
      }
      final color = unit.faction == CombatFaction.enemy
          ? const ui.Color(0xFFD96E52)
          : isHero
          ? const ui.Color(0xFFFFB447)
          : const ui.Color(0xFF62C5D0);
      canvas.drawCircle(
        ui.Offset(x, y),
        radius + 2,
        ui.Paint()..color = const ui.Color(0x33202A30),
      );
      final rivetPose =
          game?._reviewImages['rivet_${unit.windupRemaining > 0
              ? 'attack'
              : unit.state == CombatState.moving
              ? 'run'
              : 'idle'}'];
      final characterKey = isHero
          ? null
          : unit.faction == CombatFaction.enemy
          ? unit.maxHealth >= 100
                ? 'character_scrapmaw'
                : unit.maxHealth >= 50
                ? 'character_raider_bruiser'
                : 'character_raider_basic'
          : 'character_rivetguard';
      final characterImage = characterKey == null
          ? null
          : game?._reviewImages[characterKey];
      final actorImage = isHero ? rivetPose : characterImage;
      final actorWidth = isHero
          ? radius * 3.4
          : unit.faction == CombatFaction.enemy
          ? unit.maxHealth >= 100
                ? radius * 5.5
                : unit.maxHealth >= 50
                ? radius * 4.0
                : radius * 3.3
          : radius * 3.4;
      final actorHeight = isHero
          ? radius * 4.4
          : unit.faction == CombatFaction.enemy
          ? unit.maxHealth >= 100
                ? radius * 4.6
                : radius * 4.8
          : radius * 4.4;
      final hasActorImage = game?.reviewArtwork == true && actorImage != null;
      if (hasActorImage) {
        canvas.drawImageRect(
          actorImage,
          ui.Rect.fromLTWH(
            0,
            0,
            actorImage.width.toDouble(),
            actorImage.height.toDouble(),
          ),
          ui.Rect.fromCenter(
            center: ui.Offset(x, y - radius * 0.7),
            width: actorWidth,
            height: actorHeight,
          ),
          ui.Paint()..filterQuality = ui.FilterQuality.low,
        );
      } else {
        canvas.drawCircle(ui.Offset(x, y), radius, ui.Paint()..color = color);
      }
      if (!hasActorImage) {
        canvas.drawCircle(
          ui.Offset(x + radius * 0.22, y - radius * 0.1),
          radius * 0.13,
          ui.Paint()..color = const ui.Color(0xFF202A30),
        );
      }
      final barWidth = radius * 2.5;
      final actorBottom = hasActorImage
          ? y - radius * 0.7 + actorHeight / 2
          : y + radius;
      final barRect = ui.Rect.fromLTWH(
        x - barWidth / 2,
        actorBottom + 3,
        barWidth,
        3,
      );
      canvas.drawRect(barRect, ui.Paint()..color = const ui.Color(0xFF111719));
      canvas.drawRect(
        barRect.topLeft &
            ui.Size(barWidth * unit.health / unit.maxHealth, barRect.height),
        ui.Paint()..color = const ui.Color(0xFF9CDD74),
      );
      if (unit.state == CombatState.stunned) {
        _drawBadge(
          canvas,
          'STUN',
          x,
          y - radius * 2.4,
          0xFFFFE8C8,
          background: 0xE6A9473B,
        );
      }
    }
    for (final effect in game?._combatEffects ?? const <CombatEffectFlash>[]) {
      final strip = game?._reviewImages[effect.kind];
      if (strip == null) continue;
      final frame = (effect.progress * 3).floor().clamp(0, 2);
      final frameWidth = strip.width / 3;
      final x =
          panelRect.left +
          16 +
          battleWidth * effect.positionMm / session.combat.worldLengthMm;
      final y = laneTop + effect.lane * laneSpacing - radius;
      final side = effect.kind == 'unit_deploy' ? radius * 5 : radius * 3.2;
      canvas.drawImageRect(
        strip,
        ui.Rect.fromLTWH(
          frame * frameWidth,
          0,
          frameWidth,
          strip.height.toDouble(),
        ),
        ui.Rect.fromCenter(center: ui.Offset(x, y), width: side, height: side),
        ui.Paint()..filterQuality = ui.FilterQuality.low,
      );
    }
    _drawCombatCallouts(canvas, panelRect, laneTop, laneSpacing, battleWidth);
    final footerY = panelRect.bottom - 20;
    final phaseText = switch (session.phase) {
      BattlePhase.preparation => 'WAVE 1/${session.waves.length} · READY',
      BattlePhase.combat =>
        'WAVE ${session.waveIndex + 1}/${session.waves.length} · TICK ${session.elapsedTicks}',
      BattlePhase.intermission =>
        'WAVE ${session.waveIndex + 1} CLEAR · +${session.lastWaveReward} SCRAP · REBUILD',
      // Battle scrap is spent inside the mission; the workshop screen lists
      // the ledger grants actually paid (mission_grants.dart).
      BattlePhase.victory => 'MISSION CLEAR',
      BattlePhase.defeat => 'WAYFARER DISABLED',
    };
    canvas.drawParagraph(
      _paragraph(
        phaseText,
        9,
        0xFFB3E1D7,
        bold: true,
        width: panelRect.width - 28,
      ),
      ui.Offset(panelRect.left + 14, footerY),
    );
  }

  void _drawCombatCallouts(
    ui.Canvas canvas,
    ui.Rect panelRect,
    double laneTop,
    double laneSpacing,
    double battleWidth,
  ) {
    final callouts = game?.combatCallouts ?? const <CombatCallout>[];
    final stackedByTarget = <int, int>{};
    for (final callout in callouts) {
      Combatant? target;
      for (final candidate in session.combat.combatants) {
        if (candidate.id == callout.targetId) {
          target = candidate;
          break;
        }
      }
      final x = target == null
          ? panelRect.left + 18
          : panelRect.left +
                16 +
                battleWidth *
                    (target.positionMm / session.combat.worldLengthMm).clamp(
                      0.0,
                      1.0,
                    );
      final lane = target?.lane ?? 1;
      final stack = stackedByTarget.update(
        callout.targetId,
        (count) => count + 1,
        ifAbsent: () => 0,
      );
      final y =
          laneTop +
          lane * laneSpacing -
          24 -
          stack * 18 -
          18 * callout.progress;
      _drawBadge(canvas, callout.text, x, y, 0xFFFFD36A);
    }
  }

  void _drawBadge(
    ui.Canvas canvas,
    String text,
    double centerX,
    double top,
    int textColor, {
    int background = 0xE61B2228,
  }) {
    final textLayout = _paragraph(text, 9, textColor, bold: true);
    final width = math.max(34.0, textLayout.maxIntrinsicWidth + 10);
    final rect = ui.Rect.fromLTWH(centerX - width / 2, top, width, 15);
    canvas.drawRRect(
      ui.RRect.fromRectAndRadius(rect, const ui.Radius.circular(4)),
      ui.Paint()..color = ui.Color(background),
    );
    canvas.drawParagraph(
      textLayout,
      ui.Offset(
        rect.left + (width - textLayout.maxIntrinsicWidth) / 2,
        top + 2,
      ),
    );
  }

  ui.Paragraph _paragraph(
    String value,
    double fontSize,
    int color, {
    bool bold = false,
    double width = 380,
  }) {
    final builder =
        ui.ParagraphBuilder(
            ui.ParagraphStyle(
              fontSize: fontSize,
              fontFamily: 'sans-serif',
              fontWeight: bold ? ui.FontWeight.w700 : ui.FontWeight.w400,
            ),
          )
          ..pushStyle(ui.TextStyle(color: ui.Color(color)))
          ..addText(value);
    return builder.build()..layout(ui.ParagraphConstraints(width: width));
  }
}
