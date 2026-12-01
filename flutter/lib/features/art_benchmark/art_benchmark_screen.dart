import 'dart:math' as math;

import 'package:flutter/material.dart';
import 'package:flutter/services.dart' show rootBundle;

import '../../data/shared_content.dart';
import '../../design_system/tokens.dart';
import '../../progression/campaign_progress.dart';
import '../workshop/workshop_screen.dart';

enum _BenchmarkLayout { portrait, landscape }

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

  static const _elements = <String>[
    'Rivet',
    'Rivetguard',
    'Representative enemies',
    'Starter gear catalogue',
    'Mechanical board',
    'Fortress',
    'Copperwash battlefield',
    'Combat VFX',
    'Gear shop',
    'Gameplay HUD',
    'Victory screen',
    'Campaign map',
    'Scrapstorm event card',
    'Reward chest',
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

    await Navigator.of(context).push<void>(
      MaterialPageRoute<void>(
        builder: (_) => WorkshopScreen(
          levelIndex: 0,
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

  final List<String> elements;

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
        for (final element in elements)
          ListTile(
            dense: true,
            contentPadding: EdgeInsets.zero,
            leading: const Icon(
              Icons.radio_button_unchecked,
              size: 18,
              color: Colors.white54,
            ),
            title: Text(element, style: const TextStyle(fontSize: 12)),
            trailing: const Text(
              'OPEN',
              style: TextStyle(
                color: GbColors.amber,
                fontSize: 9,
                fontWeight: FontWeight.w800,
              ),
            ),
          ),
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
