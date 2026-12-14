# OmniChord FL

Instrument VST3 inspiré de l'Omnichord, pour FL Studio (Windows).

## Fonctionnement
Interface inspirée de l'Omnichord, redimensionnable (ratio 2:1), boîtier crème en plastique mat avec légère usure.
- **Matrice d'accords 3 x 12** (Majeur / Mineur / 7e, en cycle des quintes Eb Bb F C G D A E B F# Db Ab). Maintenir un bouton joue l'accord (pad), glisser change d'accord.
- **Strumplate verticale** : glisser dessus joue l'arpège (son pincé de harpe) sur les notes de l'accord courant.
- **AUTO ARP** : joue l'arpège tout seul tant qu'un accord est tenu (cadence 1/4 à 1/32, motifs Up / Down / Up-Down / Random, synchronisé au tempo de FL).
- **MEMORY** : l'accord continue après avoir relâché le bouton (Hold).
- **Boîte à rythmes** : ROCK, WALTZ, SLOW ROCK, LATIN, FOX TROT, SWING (un appui lance, un second appui arrête). Suit le tempo de FL quand la lecture tourne, sinon utilise RHYTHM TEMPO.
- **Volumes** harpe / accords / rythme (boutons + et -), **REVERB**, réglages de son (attack, release, cutoff, detune, decay, tone, octave, range).

## Jouer depuis le piano roll (n'importe quel canal MIDI)
Noms de notes au format FL Studio (C5 = do central = MIDI 60).

| Notes FL | MIDI | Rôle |
|---|---|---|
| C2-B2 | 24-35 | accords majeurs (même racine que l'octave au-dessus) |
| C3-B3 | 36-47 | accords majeurs, racine = nom de la note |
| C4-B4 | 48-59 | accords mineurs |
| C5-B5 | 60-71 | accords de septième |
| C6-B7 | 72-95 | 12 touches de la strumplate (repliées par octave) : notes de l'arpège |

## Clavier de l'ordinateur
Le plugin prend le focus clavier dès que la souris le survole (plus besoin de cliquer dans une zone).
- Accords (clavier AZERTY, par position physique) : majeurs `A Z E R T Y U I O P ^ $`, mineurs `Q S D F G H J K L M ù µ`, 7e `W X C V B N , ; : =`.
- Arpège : rangée de chiffres `& é " ' ( § è ! ç à ) -` **ou** pavé numérique. Les notes s'accordent toujours à l'accord maintenu.
- Les touches enfoncées (clavier, souris ou MIDI de FL) s'allument sur l'interface.
- Le clavier n'est lu que lorsque la fenêtre du plugin a le focus (un clic ou le survol suffit) ; il est relâché dès que tu quittes FL.
- Pavé numérique `0` = Auto Arp, `/` = Hold.

## Sorties séparées (accords / arpège)
Le plugin a 4 sorties stéréo : **Mix**, **Chords**, **Arp**, **Rhythm**.
Dans FL Studio : roue dentée du plugin (en haut à gauche de la fenêtre) > onglet *Wrapper* > *Processing* > **Set** (ou "Sorties") : assigner Chords, Arp et Rhythm à des pistes de mixer différentes, puis les traiter ou les rendre séparément.

## Extraire les audios
- Bouton **REC STEMS** : enregistre en direct 4 fichiers WAV 24 bits : `_mix`, `_chords`, `_arp`, `_rhythm` dans `Documents/OmniChordFL`.
- La zone **Drag last take** permet de glisser les 3 fichiers directement dans le playlist/Channel sampler de FL.
- Bouton **Open folder** : ouvre le dossier.

## Compiler
Prérequis : CMake 3.22+, Visual Studio 2022 (charge de travail C++), Git.

    cmake -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --config Release --target OmniChordFL_VST3

Le plugin est généré dans `build/OmniChordFL_artefacts/Release/VST3/OmniChord FL.vst3`.
Copiez ce dossier dans `C:\Program Files\Common Files\VST3`, puis dans FL Studio : *Options > Manage plugins > Find installed plugins*.

Sans Visual Studio : poussez le dossier sur un dépôt GitHub, le workflow `.github/workflows/build.yml` compile le VST3 Windows et le propose en téléchargement (onglet Actions > Artifacts).

Une cible *Standalone* est aussi générée pour tester hors de FL.

## Téléchargement
Voir l'onglet *Releases* du dépôt : `OmniChordFL-Windows.zip` et `OmniChordFL-macOS.pkg` (Mac Apple Silicon et Intel).
