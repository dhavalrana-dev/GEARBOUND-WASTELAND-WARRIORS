import 'package:flame/game.dart';
import 'package:flutter/material.dart';
import 'package:flutter/services.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:gearbound/data/shared_content.dart';
import 'package:gearbound/features/workshop/workshop_screen.dart';
import 'package:gearbound/game/gearbound_game.dart';
import 'package:gearbound/progression/campaign_progress.dart';

void main() {
  testWidgets('combat HUD reports fortress, wave and powered output status', (
    tester,
  ) async {
    tester.view.physicalSize = const Size(1080, 3200);
    tester.view.devicePixelRatio = 2.5;
    addTearDown(tester.view.reset);
    final content = (await tester.runAsync(
      () => SharedContent.load(rootBundle),
    ))!;
    await tester.pumpWidget(
      MaterialApp(
        home: WorkshopScreen(
          levelIndex: 0,
          progress: CampaignProgress(),
          onProgressSaved: (_) async {},
          content: content,
          shopSeed: 3,
        ),
      ),
    );
    await tester.pump(const Duration(milliseconds: 100));

    expect(find.byKey(const ValueKey('combat-wave-phase')), findsOneWidget);
    expect(find.text('Wave 1/3 · PREP'), findsOneWidget);
    expect(find.byKey(const ValueKey('combat-meter-fortress')), findsOneWidget);
    expect(
      find.byKey(const ValueKey('combat-meter-fortress-value')),
      findsOneWidget,
    );
    expect(find.text('OUTPUTS 1/1'), findsOneWidget);
    expect(find.byKey(const ValueKey('combat-meter-raiders')), findsOneWidget);
    expect(find.byType(LinearProgressIndicator), findsNWidgets(2));

    final game = tester
        .widget<GameWidget<GearboundGame>>(
          find.byType(GameWidget<GearboundGame>),
        )
        .game!;
    await tester.tap(find.text('START WAVE'));
    await tester.pump(const Duration(milliseconds: 300));
    expect(game.session.phase.name, 'combat');
    expect(find.text('Wave 1/3 · LIVE'), findsOneWidget);

    // The narrow control rail used in landscape keeps the added HUD readable.
    tester.view.physicalSize = const Size(3200, 1080);
    await tester.pump(const Duration(milliseconds: 100));
    expect(tester.takeException(), isNull);
    expect(find.byKey(const ValueKey('combat-meter-fortress')), findsOneWidget);
    expect(find.text('OUTPUTS 1/1'), findsOneWidget);
  });
}
