# Gen5 Battle AI

**Project lead and BW2 AI overhaul: Para ([paraontheplanet](https://github.com/paraontheplanet)).**

Private development archive for a trainer battle AI overhaul originally developed for Blaze Black 2 Redux / Pokémon Black 2. This repository starts with the pre-Boundless R17 source snapshot (November 2026). Boundless compatibility is a separate in-progress task, not included in this baseline.

The R17 AI includes expanded switching and replacement decisions, damage and KO estimation, multi-hit handling, ability-aware matchups, priority, setup and recovery scoring, Encore and Choice-lock handling, pivot moves, retaliation, phazing, screens and Sucker Punch decisions. The original game engine remains the foundation.

## Source layout

- `analysis/battle_ai_integration/implementation/work/`: archived C, headers, ARM/Thumb assembly, linker and build scripts from CP04.
- `analysis/battle_ai_integration/implementation/`: historical test scripts and selected reports from CP04.
- `analysis/battle_ai_integration/rom_validation/repaired/release/`: corrected CP07 installer sources and input manifest.
- `docs/`: credits and provenance.

The archived code is kept byte-for-byte; no new behavioral changes or watermark patches are introduced. The R17 optimized ROM's overlay 170 matches the historical CP04/CP07 output SHA-256. The historical build and test commands reference earlier local checkpoints and ROM-derived inputs which are intentionally absent here. This is a private source snapshot, not a standalone clean-build or release package; it has not been freshly rebuilt or retested as a repository.

No full ROM, save, extracted game binary, NARC, party roster, or compiled payload is included. Do not use this archive as a ready-to-install patch. No authorization for external distribution or integration is granted by this archive. See [credits and provenance](docs/CREDITS.md) before considering release or collaboration.
