# Derive

Dérive spectrale stéréo et saturation pour le mastering, par Dietcoke audio. VST3 (Windows, macOS) et AU (macOS).

Quatre bandes dont le niveau évolue lentement et séparément à gauche et à droite, sans crossover ni modulation de phase dédiée. La dérive suit la position dans le morceau : deux exports complets aux mêmes réglages sont identiques. La saturation (Tape, Tube, Transfo) est calculée en oversampling 4x, et seules les harmoniques ajoutées y passent. Latence : 40 échantillons.

Les fréquences des bandes (Low / Low-Mid / High-Mid / High Freq) se règlent depuis les paramètres de l'hôte.

`Source/Engine.h` : moteur DSP, équivalent de `jsfx/Derive.jsfx`. `tests/engine_test.cpp` : vérifications hors ligne.
La compilation Windows et macOS se fait par GitHub Actions (`.github/workflows/build.yml`).
JUCE 8 et la police Outfit (SIL OFL 1.1) gardent leurs licences respectives.
