# D.A PRODUCTION SUBMERGE

Stereo and mono creative immersion effect. The TIDELINE interface uses six
embedded raster assets from the blue-glass concept. Controls are native JUCE
components with custom artwork and host automation attachments.

## Controls

- **Depth** deepens the tone with two cascaded low-pass stages. Zero depth
  retains the direct tone.
- **Pressure** controls linked dynamic softening and the level of three
  short reflections. The stereo taps use different timing, with no feedback.
- **Mix** controls the dry/wet blend. **Active** toggles bypass.
- Click the preset name to open five categories containing 50 factory presets.
  Parameter edits or automation display **Custom** unless all three values
  match a factory preset. Bypass is separate from factory presets.
- Drag controls or edit the numeric fields directly. Double-click a control
  to restore its default. Plugin settings are saved with the host session.

Parameter smoothing covers audible setting and bypass changes. The delay
buffer is allocated during preparation. The effect reports zero latency and
uses a conservative 160 ms tail declaration. No audio, analytics, or account
data is transmitted by the plugin.

## Build with GitHub Actions

Copy this directory to the root of a repository, including the hidden
`.github/workflows/build.yml` file. After pushing it, open **Actions →
Build SUBMERGE**. A push starts a build, and the workflow can also be started
with **Run workflow** once present on the default branch.

Download the platform artifact from the completed run and extract its nested
platform ZIP. The job builds Windows x64 VST3 and macOS universal VST3/AU
using JUCE 8.0.12. Git, CMake and network access to fetch JUCE are needed.

## Build locally

Windows with Visual Studio 2022 and Desktop development with C++:

```powershell
cmake -S . -B build -A x64
cmake --build build --config Release --parallel
```

macOS with Xcode command line tools:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release '-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64' -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0
cmake --build build --config Release --parallel
```

Bundles are in `build/Submerge_artefacts/Release`. Copy the complete
`.vst3` bundle to the host's VST3 location. On macOS, the AU `.component`
can be installed in `~/Library/Audio/Plug-Ins/Components`. Rescan the
plugins in the DAW after installation.

## Distribution and verification

This source package includes build configuration and says nothing about a
particular DAW having validated the build. The CI jobs produce development
artifacts without release signing or notarization. Verify your JUCE licence
for distribution at https://juce.com/legal/juce-8-licence/.

For a release candidate, validate each format on each architecture and
install into supported DAWs. Exercise mono/stereo, session save and reopen,
all presets, keyboard and drag interaction at minimum and maximum editor
sizes, automation and bypass during playback, sample-rate changes, and
rendering. Listen and level-check the factory bank on vocals, drums and
sustained keys. Supply signing credentials through the release pipeline if
producing signed or notarized distribution packages.
