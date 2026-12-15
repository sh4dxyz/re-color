# Moteur DSP - spec extraite de Rebound_2.amxd (patch Max lu tel quel)

Chaîne : plugin~ (3 canaux : L, R, sidechain) -> [shelf "hs" pré-FFT] -> poly~ reboundPolyFFT (FFT 512/1024/2048, overlap 2 ou 4)
-> gain (dB) x compensation d'attack -> gen~ drywet (délai dry = latence, mix).

## Par trame FFT (gen~ "processing"), bins = FFT/2 = 256/512/1024
- LFO phasor global, avancé par trame. Formes : 1=saw `p`, 2=triangle `1-|2p-1|`, 3=sinus `0.5*(sin(2πp)+1)`.
- Mode mouvement 1 : mask[i] = shape(wrap(lfoPhase + draw[i]))      (la courbe dessinée = décalage de phase par bande)
- Mode mouvement 2 : mask[i] = draw[ wrap(i + shape(lfoPhase)*bins, 0, bins-1) ]   (la courbe défile)
- Sidechain/Morph : mask[i] = |SC[i]| / (bins*k) * draw[i], k = 0.0425 si bins>1000 sinon 0.0625
- Spectral gate : vol = (mask > gate) ? mask : 0
- Lissage vectral~ `rampsmooth attack decay` (en trames) bande par bande sur vol ; vol lissé multiplie Re et Im (L et R)
- Compensation de gain de l'attack : scale(attack, 0..100 -> 1..5) multiplie le wet
- Gain -24..+24 dB sur le wet ; Mix 0..100 % ; latence 448/960/1984 samples (256/512/1024 bandes) = FFT-64
- Params : Speed 0.99..12 (Hz ou division sync), Position 0..1, Skew (axe fréquence, 0.01..4), Gate 0..1, Attack/Decay 0..100 trames,
  Shape Freq 0.01..160 (cycles des formes sine/saw/square/noise), Draw mode normal/glitchy, Direction (LFO inversé), Quality (overlap 2/4).

## Points NON déterminés (à valider contre l'original)
1. shelf pré-FFT "hs" (coeff.shelf, 700 Hz) : non reproduit
2. (résolu) Draw Mode Glitchy = comportement de DESSIN uniquement : chaque point tracé est posé normalement, et la même valeur est écrite sur une bande tirée au hasard dans les 50 suivantes (wrap). N'affecte pas le son.
3. Divisions du LFO synchronisé (calcLfoTimes) : table approximative
4. (résolu) Time Skew = exposant appliqué aux valeurs de la courbe (valeur^skew)
5. Normalisation pfft~ / fenêtre : Hann analyse+synthèse, gain unité calibré
