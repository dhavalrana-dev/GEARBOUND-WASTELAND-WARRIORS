import 'dart:math' as math;

import 'package:flutter/material.dart';
import 'package:flutter/services.dart' show rootBundle;

import '../../data/shared_content.dart';
import '../../design_system/tokens.dart';
import '../../progression/campaign_progress.dart';
import '../workshop/workshop_screen.dart';

enum _BenchmarkLayout { portrait, landscape }

enum _EvidenceKind { concept, prototype, integrationGap }

class _BenchmarkElement {
  const _BenchmarkElement({
    required this.title,
    required this.evidenceKind,
    required this.currentEvidence,
    required this.exitEvidence,
  });

  final String title;
  final _EvidenceKind evidenceKind;
  final String currentEvidence;
  final String exitEvidence;
}

/// Debug-only review scaffold for the Phase 04 ART-B compositions.
///
/// The image previews are flattened concept studies. This screen does not
/// represent a live layered battlefield, gameplay session, or device reading.
class ArtBenchmarkScreen extends StatefulWidget {
  const ArtBenchmarkScreen({super.key});

  @override
  State<ArtBenchmarkScreen> createState() => _ArtBenchmarkScreenState();
}

class _ArtBenchmarkScreenState extends State<ArtBenchmarkScreen> {
  _BenchmarkLayout _layout = _BenchmarkLayout.portrait;
  bool _showSafeGuides = true;

  static const _elements = <_BenchmarkElement>[
    _BenchmarkElement(
      title: 'Rivet',
      evidenceKind: _EvidenceKind.concept,
      currentEvidence: 'Review-only idle/run/attack sprites render from hero simulation state; accepted rigged clips remain open.',
      exitEvidence: 'Approved master with in-engine idle and light attack.',
    ),
    _BenchmarkElement(
      title: 'Rivetguard',
      evidenceKind: _EvidenceKind.concept,
      currentEvidence: 'Turnaround, limb-depth, action-pose and material-callout studies exist.',
      exitEvidence: 'Animated unit in the scene with idle, walk and attack.',
    ),
    _BenchmarkElement(
      title: 'Representative enemies',
      evidenceKind: _EvidenceKind.concept,
      currentEvidence: 'Raider, Bruiser and Scrapmaw concept studies exist; Scrapmaw has a captured live warning.',
      exitEvidence:
          'Enemies animated in-scene, including a timed Scrapmaw wind-up.',
    ),
    _BenchmarkElement(
      title: 'Starter gear catalogue',
      evidenceKind: _EvidenceKind.concept,
      currentEvidence: 'The live review board displays the starter gear studies at the active tier and rotation.',
      exitEvidence: 'Five gears, tier variants and all six state overlays readable on the live board.',
    ),
    _BenchmarkElement(
      title: 'Mechanical board',
      evidenceKind: _EvidenceKind.prototype,
      currentEvidence: 'The Flutter workshop simulates placement, rotation, undo, shop offers and combat.',
      exitEvidence: 'Benchmark gear artwork plus live drag, merge and invalid-state review.',
    ),
    _BenchmarkElement(
      title: 'Fortress',
      evidenceKind: _EvidenceKind.concept,
      currentEvidence: 'Wayfarer fortress concept exists; its approved states are not integrated.',
      exitEvidence: 'Base, damaged and producing states in the live mission.',
    ),
    _BenchmarkElement(
      title: 'Copperwash battlefield',
      evidenceKind: _EvidenceKind.concept,
      currentEvidence: 'The review mission places live actors over the composed seven-layer terrain and six props.',
      exitEvidence: 'Seven-layer scene with at least six props, actors, crop and projection checks.',
    ),
    _BenchmarkElement(
      title: 'Combat VFX',
      evidenceKind: _EvidenceKind.integrationGap,
      currentEvidence: 'Review strips for deployment, melee hit, projectile impact and defeat are wired to live combat events; pooling and production VFX remain open.',
      exitEvidence: 'Pooled hit, deploy, impact, boss-warning and defeat effects tied to simulation events.',
    ),
    _BenchmarkElement(
      title: 'Gear shop',
      evidenceKind: _EvidenceKind.prototype,
      currentEvidence: 'The Flutter workshop shows real offers and supports buy and reroll actions.',
      exitEvidence: 'Approved shop-card, cost and reroll visuals reviewed in both orientations.',
    ),
    _BenchmarkElement(
      title: 'Gameplay HUD',
      evidenceKind: _EvidenceKind.prototype,
      currentEvidence:
          'Live session values are shown in the Flutter workshop HUD.',
      exitEvidence: 'Approved HUD artwork and readable live values in portrait and landscape.',
    ),
    _BenchmarkElement(
      title: 'Victory screen',
      evidenceKind: _EvidenceKind.prototype,
      currentEvidence: 'Mission clear and defeat outcomes exist; final ART-B reward presentation is open.',
      exitEvidence: 'Distinct victory presentation with the optional rewarded-ad bonus state.',
    ),
    _BenchmarkElement(
      title: 'Campaign map',
      evidenceKind: _EvidenceKind.prototype,
      currentEvidence: 'The campaign hub shows the Copperwash route and persisted node progress.',
      exitEvidence: 'Approved region, landmark, route and node-state visuals for nodes 1–5.',
    ),
    _BenchmarkElement(
      title: 'Scrapstorm event card',
      evidenceKind: _EvidenceKind.prototype,
      currentEvidence: 'The campaign hub includes the event card and reward-track interactions.',
      exitEvidence: 'Approved event artwork paired with live title, timer, rewards and progress.',
    ),
    _BenchmarkElement(
      title: 'Reward chest',
      evidenceKind: _EvidenceKind.concept,
      currentEvidence: 'A star-milestone chest state concept exists; its ART-B animation is not integrated.',
      exitEvidence: 'Closed, anticipation and open states with a reviewed chest animation.',
    ),
  ];

  String get _imagePath => switch (_layout) {
    _BenchmarkLayout.portrait =>
      'assets/review_only/art_benchmarks/portrait_composition.png',
    _BenchmarkLayout.landscape =>
      'assets/review_only/art_benchmarks/landscape_composition.png',
  };

  double get _aspectRatio => switch (_layout) {
    _BenchmarkLayout.portrait => 9 / 16,
    _BenchmarkLayout.landscape => 16 / 9,
  };

  Future<void> _openLiveBenchmark() async {
    final SharedContent content;
    try {
      content = await SharedContent.load(rootBundle);
    } on Object catch (error) {
      if (mounted) {
        ScaffoldMessenger.of(context).showSnackBar(
          SnackBar(content: Text('Could not load benchmark data: $error')),
        );
      }
      return;
    }
    if (!mounted) return;

    final levelIndex = await showModalBottomSheet<int>(
      context: context,
      useSafeArea: true,
      builder: (context) => ListView(
        shrinkWrap: true,
        children: [
          for (final (index, level) in campaignLevels.indexed)
            if (level.id.startsWith('copperwash-') &&
                content.hasEncounter(level.id))
              ListTile(
                title: Text(level.name),
                subtitle: Text(level.id),
                onTap: () => Navigator.pop(context, index),
              ),
        ],
      ),
    );
    if (!mounted || levelIndex == null) return;

    await Navigator.of(context).push<void>(
      MaterialPageRoute<void>(
        builder: (_) => WorkshopScreen(
          levelIndex: levelIndex,
          shopSeed: 42,
          reviewArtwork: true,
          progress: CampaignProgress(),
          content: content,
          // ART-B playthroughs are isolated: never mutate the player's save.
          onProgressSaved: (_) async {},
          onCheckpoint: (_) async {},
        ),
      ),
    );
  }

  @override
  Widget build(BuildContext context) {
    final wide = MediaQuery.sizeOf(context).width >= 820;
    return Scaffold(
      appBar: AppBar(
        title: const Text('ART-B review'),
        actions: [
          IconButton(
            tooltip: 'Review starter gear states',
            icon: const Icon(Icons.settings_outlined),
            onPressed: () => Navigator.of(context).push<void>(
              MaterialPageRoute<void>(builder: (_) => const _GearReview()),
            ),
          ),
          IconButton(
            tooltip: 'Preview Copperwash layers',
            icon: const Icon(Icons.layers_outlined),
            onPressed: () => Navigator.of(context).push<void>(
              MaterialPageRoute<void>(builder: (_) => const _CopperwashScene()),
            ),
          ),
          Padding(
            padding: const EdgeInsets.only(right: 12),
            child: Center(
              child: _StatusPill(label: 'CONCEPT ONLY', color: GbColors.amber),
            ),
          ),
        ],
      ),
      body: SafeArea(
        child: Column(
          children: [
            const _ConceptNotice(),
            _Controls(
              layout: _layout,
              showSafeGuides: _showSafeGuides,
              onLayoutChanged: (value) => setState(() => _layout = value),
              onSafeGuidesChanged: (value) =>
                  setState(() => _showSafeGuides = value),
            ),
            Padding(
              padding: const EdgeInsets.fromLTRB(12, 0, 12, 8),
              child: OutlinedButton.icon(
                onPressed: _openLiveBenchmark,
                icon: const Icon(Icons.play_arrow_rounded),
                label: const Text('OPEN LIVE MISSION · ISOLATED SAVE'),
              ),
            ),
            Expanded(
              child: wide
                  ? Row(
                      crossAxisAlignment: CrossAxisAlignment.stretch,
                      children: [
                        Expanded(child: _preview()),
                        SizedBox(
                          width: 350,
                          child: _ReadinessPanel(elements: _elements),
                        ),
                      ],
                    )
                  : SingleChildScrollView(
                      padding: const EdgeInsets.fromLTRB(12, 0, 12, 20),
                      child: Column(
                        children: [
                          SizedBox(width: double.infinity, child: _preview()),
                          SizedBox(
                            height: 520,
                            child: _ReadinessPanel(elements: _elements),
                          ),
                        ],
                      ),
                    ),
            ),
          ],
        ),
      ),
    );
  }

  Widget _preview() => LayoutBuilder(
    builder: (context, constraints) {
      final width = math.min(
        constraints.maxWidth,
        constraints.maxHeight * _aspectRatio,
      );
      final height = width / _aspectRatio;
      return Center(
        child: InteractiveViewer(
          minScale: 0.75,
          maxScale: 3,
          child: Container(
            width: width,
            height: height,
            clipBehavior: Clip.antiAlias,
            decoration: BoxDecoration(
              color: GbColors.deepSteel,
              border: Border.all(color: GbColors.brass, width: 2),
              borderRadius: BorderRadius.circular(12),
            ),
            child: Stack(
              fit: StackFit.expand,
              children: [
                Image.asset(
                  _imagePath,
                  fit: BoxFit.fill,
                  semanticLabel:
                      '${_layout.name} flattened gameplay composition concept',
                ),
                if (_showSafeGuides)
                  const IgnorePointer(
                    child: CustomPaint(painter: _SafeAreaGuidesPainter()),
                  ),
              ],
            ),
          ),
        ),
      );
    },
  );
}

class _GearReview extends StatefulWidget {
  const _GearReview();
  @override
  State<_GearReview> createState() => _GearReviewState();
}

class _GearReviewState extends State<_GearReview> {
  String state = 'available';
  static const folder = 'assets/review_only/art_benchmarks/gears';
  static const gears = {
    'core.wayfarer': 'Wayfarer Core',
    'drive.coupler': 'Drive Coupler',
    'boost.ratchet': 'Ratchet Booster',
    'unit.rivetguard': 'Rivetguard Press',
    'turret.spark': 'Spark Turret',
  };

  @override
  Widget build(BuildContext context) => Scaffold(
    appBar: AppBar(title: const Text('Starter gear review')),
    body: SafeArea(
      child: ListView(
        padding: const EdgeInsets.all(16),
        children: [
          DropdownButton<String>(
            value: state,
            items: [
              for (final s in const [
                'available',
                'powered',
                'unpowered',
                'producing',
                'blocked',
                'merge',
                'jammed',
                'conflicted',
                'selected',
                'dragging',
                'valid',
                'invalid',
              ])
                DropdownMenuItem(value: s, child: Text(s)),
            ],
            onChanged: (value) {
              if (value != null) setState(() => state = value);
            },
          ),
          for (final gear in gears.entries) ...[
            Text(gear.value),
            Wrap(
              spacing: 16,
              children: [
                for (var tier = 1; tier <= 3; tier++)
                  Column(
                    children: [
                      SizedBox.square(
                        dimension: 48,
                        child: Stack(
                          fit: StackFit.expand,
                          children: [
                            Image.asset(
                              '$folder/${gear.key}_t0${tier}_v001.png',
                            ),
                            if (state != 'available')
                              Image.asset('$folder/overlay_${state}_v001.png'),
                          ],
                        ),
                      ),
                      Text('Tier $tier'),
                    ],
                  ),
              ],
            ),
            const Divider(),
          ],
        ],
      ),
    ),
  );
}

class _CopperwashScene extends StatelessWidget {
  const _CopperwashScene();

  Widget _image(String name) => Image.asset(
    'assets/review_only/art_benchmarks/copperwash/$name.webp',
    fit: BoxFit.fill,
    excludeFromSemantics: true,
  );

  @override
  Widget build(BuildContext context) => Scaffold(
    appBar: AppBar(title: const Text('Copperwash terrain study')),
    body: SafeArea(
      child: Center(
        child: AspectRatio(
          aspectRatio: 16 / 9,
          child: LayoutBuilder(
            builder: (_, bounds) {
              final w = bounds.maxWidth;
              final h = bounds.maxHeight;
              return Stack(
                fit: StackFit.expand,
                children: [
                  for (final layer in const [
                    'sky',
                    'distant_silhouettes',
                    'far_architecture',
                    'mid_background',
                    'near_background',
                    'gameplay_ground',
                  ])
                    _image(layer),
                  for (final (name, x, baseline, width) in const [
                    ('water_tank', .03, .57, .11),
                    ('signpost', .84, .61, .075),
                    ('generator_husk', .71, .66, .09),
                    ('pipe_cluster', .16, .79, .085),
                    ('scrap_pile_b', .85, .91, .11),
                    ('rock_a', .04, .94, .13),
                  ])
                    Positioned(
                      left: x * w,
                      bottom: (1 - baseline) * h,
                      width: width * w,
                      child: _image(name),
                    ),
                  _image('foreground'),
                ],
              );
            },
          ),
        ),
      ),
    ),
  );
}

class _Controls extends StatelessWidget {
  const _Controls({
    required this.layout,
    required this.showSafeGuides,
    required this.onLayoutChanged,
    required this.onSafeGuidesChanged,
  });

  final _BenchmarkLayout layout;
  final bool showSafeGuides;
  final ValueChanged<_BenchmarkLayout> onLayoutChanged;
  final ValueChanged<bool> onSafeGuidesChanged;

  @override
  Widget build(BuildContext context) => Padding(
    padding: const EdgeInsets.fromLTRB(12, 8, 12, 10),
    child: Wrap(
      alignment: WrapAlignment.center,
      crossAxisAlignment: WrapCrossAlignment.center,
      spacing: 10,
      runSpacing: 8,
      children: [
        SegmentedButton<_BenchmarkLayout>(
          segments: const [
            ButtonSegment(
              value: _BenchmarkLayout.portrait,
              icon: Icon(Icons.stay_current_portrait),
              label: Text('Portrait'),
            ),
            ButtonSegment(
              value: _BenchmarkLayout.landscape,
              icon: Icon(Icons.stay_current_landscape),
              label: Text('Landscape'),
            ),
          ],
          selected: {layout},
          onSelectionChanged: (selection) => onLayoutChanged(selection.first),
        ),
        FilterChip(
          selected: showSafeGuides,
          avatar: const Icon(Icons.crop_free, size: 18),
          label: const Text('Safe-area guides'),
          onSelected: onSafeGuidesChanged,
        ),
      ],
    ),
  );
}

class _ConceptNotice extends StatelessWidget {
  const _ConceptNotice();

  @override
  Widget build(BuildContext context) => Container(
    width: double.infinity,
    margin: const EdgeInsets.fromLTRB(12, 10, 12, 0),
    padding: const EdgeInsets.all(12),
    decoration: BoxDecoration(
      color: const Color(0xFF493D2A),
      border: Border.all(color: GbColors.brass),
      borderRadius: BorderRadius.circular(10),
    ),
    child: const Text(
      'The concept preview is flattened. Open the live mission to inspect the '
      'current Flutter simulation in either orientation; approved artwork, '
      'layer integration, technical review and device reading remain open.',
      style: TextStyle(color: Color(0xFFFFF0CB), fontSize: 12),
    ),
  );
}

class _ReadinessPanel extends StatelessWidget {
  const _ReadinessPanel({required this.elements});

  final List<_BenchmarkElement> elements;

  @override
  Widget build(BuildContext context) => Card(
    margin: const EdgeInsets.all(10),
    color: GbColors.panel,
    child: ListView(
      padding: const EdgeInsets.fromLTRB(12, 8, 12, 14),
      children: [
        Row(
          children: [
            const Expanded(
              child: Text(
                'ART-B readiness · 0/14',
                style: TextStyle(fontWeight: FontWeight.w800),
              ),
            ),
            _StatusPill(label: 'OPEN', color: GbColors.amber),
          ],
        ),
        const SizedBox(height: 4),
        const Text(
          'Each item stays open until it is reviewed in the live benchmark.',
          style: TextStyle(color: Colors.white70, fontSize: 12),
        ),
        const SizedBox(height: 8),
        for (final element in elements) _ReadinessTile(element: element),
        const Divider(),
        const Text(
          'Material reference',
          style: TextStyle(fontWeight: FontWeight.w800),
        ),
        const SizedBox(height: 8),
        ClipRRect(
          borderRadius: BorderRadius.circular(8),
          child: Image.asset(
            'assets/review_only/art_benchmarks/material_library.png',
            fit: BoxFit.contain,
            semanticLabel: 'Unapproved fifteen-material concept sheet',
          ),
        ),
        const SizedBox(height: 6),
        const Text(
          'Concept reference only · exact ramp and owner review remain open.',
          style: TextStyle(color: Colors.white60, fontSize: 11),
        ),
      ],
    ),
  );
}

class _ReadinessTile extends StatelessWidget {
  const _ReadinessTile({required this.element});

  final _BenchmarkElement element;

  @override
  Widget build(BuildContext context) {
    final (label, color, icon) = switch (element.evidenceKind) {
      _EvidenceKind.concept => (
        'CONCEPT',
        GbColors.amber,
        Icons.image_outlined,
      ),
      _EvidenceKind.prototype => (
        'PROTOTYPE',
        GbColors.technologyCyan,
        Icons.play_circle_outline_rounded,
      ),
      _EvidenceKind.integrationGap => (
        'MISSING',
        Colors.white60,
        Icons.hourglass_empty_rounded,
      ),
    };

    return ExpansionTile(
      tilePadding: EdgeInsets.zero,
      childrenPadding: const EdgeInsets.fromLTRB(12, 0, 12, 12),
      leading: Icon(icon, size: 18, color: color),
      title: Text(element.title, style: const TextStyle(fontSize: 12)),
      trailing: _StatusPill(label: label, color: color),
      children: [
        Align(
          alignment: Alignment.centerLeft,
          child: Column(
            crossAxisAlignment: CrossAxisAlignment.start,
            children: [
              Text(
                'Current evidence: ${element.currentEvidence}',
                style: const TextStyle(color: Colors.white70, fontSize: 11),
              ),
              const SizedBox(height: 6),
              Text(
                'ART-B exit: ${element.exitEvidence}',
                style: const TextStyle(color: Colors.white60, fontSize: 11),
              ),
              const SizedBox(height: 6),
              const Text(
                'Approval state: OPEN',
                style: TextStyle(
                  color: GbColors.amber,
                  fontSize: 10,
                  fontWeight: FontWeight.w800,
                ),
              ),
            ],
          ),
        ),
      ],
    );
  }
}

class _StatusPill extends StatelessWidget {
  const _StatusPill({required this.label, required this.color});

  final String label;
  final Color color;

  @override
  Widget build(BuildContext context) => Container(
    padding: const EdgeInsets.symmetric(horizontal: 8, vertical: 4),
    decoration: BoxDecoration(
      color: color.withAlpha(35),
      border: Border.all(color: color.withAlpha(150)),
      borderRadius: BorderRadius.circular(999),
    ),
    child: Text(
      label,
      style: TextStyle(
        color: color,
        fontSize: 10,
        fontWeight: FontWeight.w900,
        letterSpacing: 0.5,
      ),
    ),
  );
}

class _SafeAreaGuidesPainter extends CustomPainter {
  const _SafeAreaGuidesPainter();

  @override
  void paint(Canvas canvas, Size size) {
    final paint = Paint()
      ..color = Colors.white.withAlpha(150)
      ..style = PaintingStyle.stroke
      ..strokeWidth = 1.25;
    final safeRect = Rect.fromLTWH(
      size.width * 0.05,
      size.height * 0.05,
      size.width * 0.9,
      size.height * 0.9,
    );
    canvas.drawRRect(
      RRect.fromRectAndRadius(safeRect, const Radius.circular(8)),
      paint,
    );
    final centerX = size.width / 2;
    canvas.drawLine(
      Offset(centerX, safeRect.top),
      Offset(centerX, safeRect.bottom),
      paint..color = Colors.white.withAlpha(70),
    );
  }

  @override
  bool shouldRepaint(covariant _SafeAreaGuidesPainter oldDelegate) => false;
}
