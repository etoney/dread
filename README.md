# Torment — horror texture designer

An original synth for horror and thriller sound design (VST3 / AU, built with JUCE): layered sources, one-knob "make it worse" macros, an 8-lane step sequencer, and a jumpscare zone. It uses no samples. Every sound is synthesized.

## Sound engine
| Layer | What it is |
|---|---|
| **Drone** | The bed everything is built on. **Drone Type** picks one of 17 synthesized engines (`Source/DroneTypes.h`): Classic Saws (the original: 5 detuned band-limited saws with random pitch drift), Grave Pressure, Dread Pulse, Hull Groan, Bowed Rust, Dying Machine, Ritual Hum, Choir of the Damned, Throat of Hell, Wraith Wail, Void Breath, Bone Flute, Abyss Cluster, Endless Descent, Glass Specter, Locust Swarm, Dead Radio. *Twist* (Classic: detune) makes each type more wrong in its own way; *Fold* = wavefolder; *Sub* = sub sine. `droneType` was appended last and defaults to Classic, so pre-1.14 sessions sound identical |
| **Metal** | Noise-bowed comb resonator pair at an inharmonic ratio (2.756×): bowed cymbals, scraped rails |
| **Air** | Noise through two drifting formant filters: breathy, whisper-like movement |
| **Broken Piano** | Physical-model piano with stretched partials on detuned string pairs. *Break* knocks keys out of tune (the same key is always wrong the same way), kills some keys and partials, and adds string rattle |
| **Demon Whispers** | Two whisperers speaking random syllables with sibilants. *Demon* lowers the vocal tract and adds a period-doubled growl. Syllable speed follows Air *Motion* |
| **Twisted Strings** | Bowed string section per note: 8 players with their own tuning, bow timing and late-blooming vibrato, stick-slip bow noise and a violin/viola/cello body resonance. *Sinister* = players drift and slide apart, wide slow vibrato, sul ponticello, cluster notes, bow tremolo, sagging pitch |
| **Hell's Bells** | Modal church bell with real bell partial tuning (hum, prime, tierce, quint, nominal...), beating mode pairs and a clapper strike. *Sinister* = cursed tuning (minor 2nd, tritone, flat octaves), faster beating, doom sub-octave, darker strike, sinking pitch |
| **Ghost Piano** | The original additive Torment piano: glassy, bell-like stretched partials on detuned string pairs. *Break* = out-of-tune keys, missing overtones, rattle, dead keys |
| **Demented Pipe Organ** | Additive pipe ranks (16' to mixtures and reeds). *Stops* = soft flute → full organ; *Dement* = ranks out of tune with each other, tremulant, wind-starved wobble, sagging pitch, a ciphering wrong pipe |
| **Heartbeat** | Lub-dub heartbeat while a key is held. *Rate* in BPM; *Panic* speeds it up over time, makes it irregular and pounding |
| **Rusty Chains** | Link-on-link impacts in little cascades through three banks of metal resonators, plus rusty grinding and creaks. *Rattle* = slow clinks → frantic shaking; *Rust* = duller links + more grinding |
| **Sting zone** | Notes **C6 and up** fire one-shot jumpscares. *Sting Type*: Slam, Shriek Stabs, Sub Boom, Metal Crash. Stings skip Crush/Distortion/Gate so they hit at full force |

**Macros**
- **TORMENT**: one knob that raises pitch drift, darkens the filter, adds ring mod, sub, whisper, wobble and reverb size together.
- **CRUSH**: low-end body boost plus heavy saturation.

**RAISE HELL** button: re-rolls every effect within one of 11 characters (often blended with a second, sometimes with a wildcard effect pushed hard), never repeating the last character, with rules that keep loudness, wet level and distortion musical and leave every knob live as a starting point. Sources, envelope, stings and output are untouched.

**FX chain:** Ring mod → Crush → Distortion (Tube, Tape, Fuzz, Wavefold, Bitcrush, Blown Speaker, with Drive / Tone / Mix) → 16-step tempo-synced **Step Sequencer** (Ratchet/Reverse → Gate → Filter → Pan) → Wobble (tape warble) → Ping-pong delay → 8-line FDN reverb (up to ~13 s tails) → Output.

**Step Sequencer** (1.15.0, ported from Possessed, `Source/StepSequencer.h`): eight lanes over 16 steps, edited one lane at a time: GATE (the original gate0..15 + Depth + Rate), PAN, FILTER, PITCH (re-pitches drone/sub/metal ±12 st), DRONE (per-step drone type; empty steps play the type set on the plate, and the next step's type is started a step early so it comes in sounding), CHANCE, RATCHET, REVERSE, plus Swing, Steps and an ON switch. The `seq*` params are appended last and default to "does nothing" with ON off. Sessions/presets saved before 1.15 have no `seqOn`; they load with ON = (Gate Depth > 0), so they render bit-identically.

46 factory presets: Init (Clean), Unease, Basement Hum, Bowed Morgue, Whispers Behind You, Heartbeat Gate, Asylum Pulse, Total Dread, Shock Stabs, Broken Piano, Demonic Whispers, Haunted Parlor, Rusty Chains, Dungeon, Twisted Strings, Funeral Bells, Hell's Bells, Church Bells (Clean), Satanic Strings, Ghost Piano, Demented Organ, Heartbeat, Panic Attack, plus 19 under DRONE TYPES: Grave Pressure, Rusted Cello, Choir of the Damned, Ritual Chamber, Locusts, Ghost Ship, Dread Pulse, The Abyss, Endless Descent, Bone Flute Lament, Dead Radio, Throat of Hell, Dying Machine, Glass Specter, Void Breath, Wraith Wail, Black Mass, Possession Ritual, Swarm in the Walls, plus 4 under STEP SEQUENCER: Shifting Spirits, Cursed Melody, Malfunction, Speaking in Tongues.

## Installer (macOS)
Torment has its own installer, separate from the Castle Danger Mix System installer. CI builds
`Torment-v<version>-macOS-installer.pkg` on every push to `main`, installs it on the CI Mac to check it, and publishes it
next to the zip on the `downloads-macos` branch. To build it yourself after a Release build: `bash installer/mac/build.sh`.

What it installs: `Torment.vst3` to `/Library/Audio/Plug-Ins/VST3`, `Torment.component` to `/Library/Audio/Plug-Ins/Components`,
and the guides to `/Applications/Castle Danger Music Company/Guides`. There is no standalone app. It clears the
quarantine flag, resets the Audio Unit cache, and moves a hand-installed copy in `~/Library/Audio/Plug-Ins` aside so the DAW
doesn't see two. It is unsigned until the Apple Developer ID secrets (the same ones the Mix System installer uses) are added
to this repo, so the first open needs **System Settings > Privacy & Security > Open Anyway**.

## Installer (Windows)
CI also builds an unsigned `Torment-v<version>-Windows-installer.exe` (Inno Setup, script in `installer/windows/`) on every
push to `main`, installs and uninstalls it on the Windows runner to check it, and publishes it next to the zip on the
`downloads-windows` branch. It puts `Torment.vst3` in `C:\Program Files\Common Files\VST3` (replacing an older copy there)
and the guides in `C:\Program Files\Castle Danger Music Company\Guides`, with an uninstaller under Settings > Apps.
It isn't code-signed, so SmartScreen asks for **More info > Run anyway** the first time.
To build it yourself after a Release build on Windows: `pwsh installer/windows/build.ps1` (needs Inno Setup 6).

## Building
Requirements: CMake 3.22+, Git, and a C++17 compiler (Xcode on macOS, Visual Studio 2022 on Windows). JUCE is downloaded automatically.

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target Torment_VST3   # add Torment_AU on macOS
```
The output goes to `build/Torment_artefacts/Release/`. Copy `Torment.vst3` to:
- macOS: `~/Library/Audio/Plug-Ins/VST3/` (and `Torment.component` to `~/Library/Audio/Plug-Ins/Components/`)
- Windows: `C:\Program Files\Common Files\VST3\`

**No compiler?** Push this folder to a GitHub repo. The included workflow (`.github/workflows/build.yml`) builds the macOS and Windows plugins and attaches them as downloadable artifacts on the Actions tab.

On macOS, unsigned builds may need: `xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/Torment.vst3`

## Offline DSP test
`Source/DreadEngine.h` doesn't depend on JUCE. Run `cmake --build build --target torment_render && ./build/torment_render demo.wav` to render a 20-second demo.
`torment_drone_types_test [outdir]` checks every drone type (finite and stable at extreme settings, 44.1/96 kHz, low and high notes, loudness within 4 dB of Classic) and can write one wav per type. `TormentPresetDemo <outdir>` renders every DRONE TYPES preset through the real plugin.
`torment_seq_test` checks the step sequencer (ON with neutral lanes is bit-identical to OFF; every lane finite and under full scale at 44.1/48/96 kHz; worst-case CPU of a 16-type DRONE lane). `TormentRenderAll <outdir>` renders every factory preset through the real plugin and saves its session state; `TormentRenderAll <outdir> --state <file> <name>` renders a saved session (used to check old sessions against the previous release).

## Update checker

When the plugin window opens, the plugin checks <https://castledangermusic.com/wp-content/uploads/cdm/plugin-versions.json> on a background thread (at most once a day, shared by every Castle Danger plugin on the computer). If that file lists a newer version for this plugin, a small **UPDATE** lamp appears on the Castle Danger plate; clicking it opens the download page on castledangermusic.com. The plugin never downloads or installs anything, and stays silent when offline. The code is `Source/CDUpdate.h`, identical in every Castle Danger plugin.

**Releasing:** after a new build is downloadable on the site, raise this plugin's `version` in `wp-content/uploads/cdm/plugin-versions.json` on the site (CD Connect `write_file`). Don't raise it before the download is live, or users will be sent to the old build.

To turn the check off on a machine, create an empty file named `no-update-check` in `~/Library/Application Support/Castle Danger/` (macOS) or `%APPDATA%\Castle Danger\` (Windows).

**Session restore** (1.15.1): a reopened session always comes back on the preset and settings it was saved with. Some hosts send a stale program change right after restoring a session (seen in Fender Studio Pro: Torment came back on "Unease"), so `setCurrentProgram` (the host's entry point) ignores a program change within 3 s of `setStateInformation` or one for the preset that's already current; the plugin's own preset menu uses `loadProgram`, which always loads. Every preset change is also reported to the host, so its "Program" value never goes stale. `TormentStateTest` (test/state_restore_test.cpp, run in CI) checks this.
