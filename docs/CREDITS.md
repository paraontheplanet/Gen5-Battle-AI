# Credits and provenance

## Para (paraontheplanet)

Project lead, BW2 battle AI design, adaptation, extensions and testing direction, with AI-assisted implementation and analysis.

## jojobear13 and Shin Pokémon Red contributors

Part of `shin_core.c` is code ported directly from Shin Pokémon Red assembly to C, not only inspired by its rules.

Source: [Shin Pokémon Red, commit a7a9b1361e55aaa5afed6b5d14b5e7bd44002179](https://github.com/jojobear13/shinpokered/tree/a7a9b1361e55aaa5afed6b5d14b5e7bd44002179)

| This repository (`shin_core.c`) | Shin Pokémon Red | Relationship |
|---|---|---|
| `base_score` | `ScoreAIParty` in `custom_functions/func_ai.asm` | Direct port of the scoring steps, values and quirks, with small BW2 adaptations |
| `shin_decide_attack` (parts) | `AIMoveChoiceModification4` in `engine/battle/trainer_ai.asm` | Direct port of the low-HP check and most switch-chance checks; Yawn, Choice, Encore, immunity and resistance handling are BW2 additions |

The ported code is an estimated 2–3% of the C/assembly source by line count. Other files call this core or connect it to the BW2 engine.

The Shin Pokémon Red README states that the project has no open-source license and does not grant formal permissions. It asks people not to plagiarize, omit or blur credit, put original code into closed-source projects, or sell it. This archive follows those guidelines: the source is public, the ported parts are identified above, and it is non-commercial. This is not a claim of formal permission or endorsement.

Shin Pokémon Red is itself based on the [pret/pokered](https://github.com/pret/pokered) disassembly.

## Blaze Black 2 Redux and original Pokémon Black 2 developers

Underlying ROM hack and game engine. No ownership is claimed over their work or assets.

## Reuse

Original Gen 5 AI code by Para requires clear credit for any reference, port, or integration; no commercial use. These terms do not cover third-party material, and no open-source license is assigned to this repository.
