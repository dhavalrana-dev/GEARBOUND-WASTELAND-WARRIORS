import 'dart:convert';
import 'dart:io';

import 'package:integration_test/integration_test_driver.dart';

/// Host side of the ART-B device reading. Writes the frame-timing summary
/// reported by `integration_test/artb_device_benchmark_test.dart` to
/// `ARTB_OUT` (default `build/artb`).
Future<void> main() => integrationDriver(
  responseDataCallback: (data) async {
    if (data == null) return;
    final out = Directory(Platform.environment['ARTB_OUT'] ?? 'build/artb');
    await out.create(recursive: true);
    final file = File('${out.path}/artb_frame_summary.json');
    await file.writeAsString(
      '${const JsonEncoder.withIndent('  ').convert(data)}\n',
    );
    stdout.writeln('ART-B frame summary written to ${file.path}');
  },
);
