# Gen5 Battle AI

**Project lead and BW2 AI overhaul: Para ([paraontheplanet](https://github.com/paraontheplanet)).**

Public source archive (non-commercial reference) of a trainer battle AI overhaul developed for Blaze Black 2 Redux / Pokémon Black 2. It holds the R17 source snapshot from November 2026. Later ports to other ROM hacks are not included.

**This is not a patch.** It contains no ROM, save, extracted game binary, compiled payload or trainer data, and it cannot be built or run on its own.

## What the AI does

The original game engine remains the foundation. In NPC single battles, R17 adds:

- **Switching and replacements:** scores the actual party members, including after a KO, instead of relying only on the original checks.
- **Damage and KO estimates:** multi-hit moves, Mold Breaker-type abilities, Substitute, Focus Sash and Sturdy.
- **Choice and Encore:** recognizes bad Choice locks and unfavorable Encores and looks for a way out.
- **Move scoring:** setup, recovery, Protect, Substitute, sleep, priority, pivot moves, phazing and retaliation.
- **Screens:** fixes the stat comparison shared by the Reflect and Light Screen checks.

### Input reading

Two parts of this AI read the action the player has already confirmed for the current turn:

- **Sucker Punch:** if the AI chose Sucker Punch and the player's action would likely make it fail (a switch, a status move, or an attack that goes first), the AI changes to its next-best usable move about 80% of the time (205/256).
- **Switching:** the player's selected attack is used when deciding whether to switch out and to whom.

### Set-specific logic

Some rules recognize movesets from the project the AI was written for. They are kept to preserve the original source:

- `r17_tactics.h`: one Bastiodon moveset (Metal Burst, Rest, Fissure, Thunder Wave).
- `r4_bronzong.h`: support Bronzong and Electrode movesets.

Remove or adapt these rules when porting.

## Source layout

- `analysis/battle_ai_integration/implementation/work/`: C, headers, ARM/Thumb assembly, linker script and build scripts.
- `analysis/battle_ai_integration/implementation/`: build manifest, plus the Sucker Punch test script and its recorded results.
- `docs/`: credits and provenance.

## Build and test status

- The build scripts need ROM-derived inputs that are not included. Addresses are fixed for the Black 2-based (IREO) build used in development, identified by the hashes in `build_manifest.json`. That build has not been confirmed identical to an official Redux release.
- `check_sucker.py` imports test modules that are not included, so it is for reference only.
- Development checks ran the ARM code in an emulated CPU: 19 regression suites, 155 score and move-choice comparisons, and 60 switch and KO comparisons passed. In-game checks were limited and used a customized ROM. Only the Sucker Punch results are included here.
- Nothing was rebuilt or retested for this archive.

## Shin Pokémon Red code

Part of the switching core is a direct C port of assembly from [Shin Pokémon Red](https://github.com/jojobear13/shinpokered/tree/a7a9b1361e55aaa5afed6b5d14b5e7bd44002179) by jojobear13 and contributors, at commit `a7a9b136`. It covers `base_score` and parts of `shin_decide_attack` in `shin_core.c`, an estimated 2–3% of the C/assembly source. This archive follows the original authors' guidelines: public source, clear credit and non-commercial use. See [credits](docs/CREDITS.md) for details.

## Use and credit

Original Gen 5 AI code by Para (paraontheplanet) is shared for non-commercial reference. Clear credit is required for any reference, port, or derivative work. Please contact the author (via GitHub Issues) before integrating this code into another public ROM hack or release. No commercial use.
Suggested credit:

> Gen 5 Battle AI by Para (paraontheplanet). Switching core partly ported from Shin Pokémon Red by jojobear13 and contributors.

If you use the ported Shin Pokémon Red code, credit that project directly and follow its guidelines. These terms cover only Para's original work and grant no rights to third-party material.

This is an unofficial fan project, not affiliated with Nintendo, Creatures Inc., GAME FREAK or the Blaze Black 2 Redux team.
