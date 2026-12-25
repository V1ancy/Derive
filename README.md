# Derive

Du mouvement stéréo pour le mastering, par Dietcoke audio. VST3 (Windows, macOS) et AU (macOS).

Quatre bandes montent et descendent très lentement et séparément à gauche et à droite, comme les petits écarts d'une console et d'une
bande. La somme mono ne bouge pas et le grave (sous 150 Hz) reste au centre. Pas de crossover ni de modulation de phase. La dérive
suit la position dans le morceau : deux exports complets aux mêmes réglages sont identiques.

- **Mode** : *discret* (écart gauche/droite de 0,7 dB au plus, pour un master), *vivant* (1,3 dB, pour un bus), *ample* (1,9 dB, pour un effet).
- **Quantité** : dose le mouvement du mode choisi, de 0 à 100 %.
- **Saturation** : harmoniques douces façon bande, à 0 % par défaut.
- **Sortie**, **delta**, **bypass**.

Latence : 40 échantillons, compensée par le DAW.

![Interface](docs/interface.png)

## Télécharger

Dernière version vérifiée (liens fixes) : [Derive Windows](https://github.com/V1ancy/Derive/releases/latest/download/Derive-Windows.zip), [Derive Mac](https://github.com/V1ancy/Derive/releases/latest/download/Derive-Mac.zip).

## Build

`cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build --config Release`

`Source/Engine.h` : moteur DSP. `tests/engine_test.cpp` : vérifications hors ligne. `jsfx/Derive.jsfx` est l'ancienne version, avec tous les réglages séparés.
JUCE 8 et la police Outfit (SIL OFL 1.1) gardent leurs licences respectives.
