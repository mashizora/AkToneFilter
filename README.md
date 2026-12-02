# AkToneFilter

A Tone Filter plugin inspired by NieR:Automata.

The input runs through 48 narrow band-pass filters (F#3 to F7, Q = 40). Each band becomes a square wave at that band's RMS level, and the bands are summed and mixed with the dry signal.

Two builds share this algorithm:

| Directory | Target |
| --- | --- |
| `AudacityPlugin/` | LV2 plugin for Audacity (and other LV2 hosts) |
| `SoundEnginePlugin/`, `WwisePlugin/` | Original Wwise effect plugin |

## Audacity (LV2)

```sh
cd AudacityPlugin
make            # builds build/ToneFilter.lv2/
make install    # copies it to ~/.lv2 (macOS: ~/Library/Audio/Plug-Ins/LV2, Windows: %APPDATA%\LV2)
make test       # compares output against a model of the Wwise algorithm (needs python3 + numpy)
```

Requirements: a C++17 compiler and the LV2 headers (`lv2` package, found with `pkg-config`).

In Audacity:

1. Open **Effect → Plugin Manager** (or restart Audacity).
2. Enable **Tone Filter**. It shows up under **Effect** and in the realtime effects panel.

The only parameter is **Mix** (0 = dry, 1 = wet, default 0.5).

Notes:

- The RMS is measured over fixed 1024-frame blocks, the same as the Wwise default buffer. The plugin reports 1024 frames of latency, and Audacity compensates for it when applying the effect.
- The plugin is mono. Audacity runs one instance per channel on stereo tracks, so each channel is filtered on its own, like the Wwise version.
- The Flatpak build of Audacity may not see `~/.lv2`. If the plugin doesn't appear, install it into a folder the sandbox can read, or give the Flatpak access to `~/.lv2` (`flatpak override --user --filesystem=~/.lv2:ro org.audacityteam.Audacity`).

## Wwise

```powershell
python "C:\Program Files (x86)\Audiokinetic\Wwise 2022.1.0.8070\Scripts\Build\Plugins\wp.py" premake Authoring_Windows
python "C:\Program Files (x86)\Audiokinetic\Wwise 2022.1.0.8070\Scripts\Build\Plugins\wp.py" build Authoring_Windows -t vc160 -c Release
```
