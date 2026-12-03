import 'package:flutter/painting.dart';

import 'ui_tokens.g.dart';

export 'ui_tokens.g.dart';

/// Colors used by the current prototype UI, plus the spec's design tokens for
/// the production restyle. Keep raw hex values out of feature code.
abstract final class GbColors {
  // Prototype palette (current screens).
  static const ink = Color(0xFF1B2228);
  static const panel = Color(0xFF28333A);
  static const cream = Color(0xFFF2E4C9);
  static const amber = Color(0xFFFFA84A);

  // Production palette from shared/art/ui_tokens.json (not yet applied).
  static const deepSteel = UiTokenColors.paletteDeepSteel;
  static const gunmetal = UiTokenColors.paletteGunmetal;
  static const brass = UiTokenColors.paletteBrass;
  static const energyYellow = UiTokenColors.paletteEnergyYellow;
  static const technologyCyan = UiTokenColors.paletteTechnologyCyan;
  static const friendlyGreen = UiTokenColors.paletteFriendlyGreen;
  static const enemyRed = UiTokenColors.paletteEnemyRed;
  static const specialPurple = UiTokenColors.paletteSpecialPurple;
}
