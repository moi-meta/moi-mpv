# moi-mpv

Play local music and video with libmpv. Select audio and subtitle tracks, import playlists and forward keyboard controls on Windows x64, Linux x64, both Mac architectures, Android arm64-v8a and Android x86_64.

**[3.2.1](https://github.com/moi-meta/moi-mpv/releases/tag/v3.2.1)** · [moi SDK](https://github.com/moi-meta/moi#installation) 0.71.0 or later in the 0.x series

**Targets** Windows x64, Linux x64, macOS ARM64 and x64, Android ARM64 and x86-64

On moi 0.63.0 and newer, the decoder wakes SDL when it publishes a frame. Older SDKs keep using the polling callback. The libmpv version stays at 0.41.0.

## Rounded video and shortcuts

Draw a fitted frame with `(mpv/rounded-video! box 14)`. The radius is in logical units and is clamped to half the smaller picture dimension. The renderer clips the video texture and subtitles together. A zero radius uses the normal rectangular path. The result is a boolean, just like `playback/video!`.

Pass `'windowed` to `mpv/player-keys!` for the F shortcut alone. An unmodified press yields `'fullscreen` from `mpv/player-action`. Typing in a text field and held-key repeats pass without toggling. Use `#t` for full mpv bindings and `#f` for dialogs and other screens.

The [editor metadata](moi-editor.json) ships with this version. Run `moi deps .` in your project to load it in VS Code and Zed. For an older SDK, keep the [previous release](https://github.com/moi-meta/moi-mpv/releases/tag/v3.2.0).

## Use in a project

Run from the directory containing `moi.json`.

```sh
moi add moi-mpv@3.2.1
```

```scheme
(import
  moi-playback:playback
  moi-mpv:mpv)

(defn tracks []
  (if (memq (playback/status) '(paused playing))
      (list (mpv/audio-tracks) (mpv/subtitle-tracks))
      '()))
```

The plugin provides playback for the whole application. Load and display files through `playback/` procedures. Use `mpv/` procedures for tracks, playlists and shortcuts. See [Sona](https://github.com/moi-meta/moi/tree/main/examples/sona) and the [services guide](https://github.com/moi-meta/moi/blob/main/docs/services.md).

## Supported engines

The resolver also installs [moi-playback](https://github.com/moi-meta/moi-playback) 0.2.1. On moi 0.46–0.53 use moi-mpv 3.0.0. Use mpv 2.1.0 for moi 0.40–0.45. For moi 0.36.0 through 0.39.0, use `moi add mpv@2.0.0` on Windows and Android.

3.2.1 pins mpv 0.41.0 for every target. Desktop builds use [mpv-prebuilt](https://github.com/jason-yau/mpv-prebuilt/releases/tag/20260906162952). Android uses [libmpvkt](https://github.com/yuroyami/libmpv-kotlin-multiplatform/releases/tag/v0.3.0). Mac bundles include a private libmpv in `Contents/Frameworks` and use Core Audio. Linux needs a [Linux-capable moi checkout](https://github.com/moi-meta/moi/blob/main/docs/linux.md) and the system dependencies listed there. The application ships its own libmpv and uses PulseAudio (including PipeWire’s PulseAudio server) or ALSA. The desktop builds omit Lua scripting and script-based overlays.

## Upgrading from mpv

Use your earlier SDK to remove the old dependency with `moi remove mpv` and add `moi-mpv@3.2.1`. In `.moi` source replace the `mpv` import with `moi-mpv:mpv` to keep existing calls. Scheme libraries can use `(prefix (moi-mpv) mpv/)`. Existing 2.x archives and tags remain available.

Version 3 registers `moi.playback` and looks up `moi.playback.host` using [ABI 2](https://github.com/moi-meta/moi/blob/main/docs/plugins.md#versioned-providers). Both [tables](https://github.com/moi-meta/moi/blob/main/native/include/moi_playback.h) use revision 1. The Scheme exports are unchanged. Only one playback provider can be installed in an app.

Run `moi publish . --output out` to validate and package the source locally. The first app build downloads the pinned headers and libraries for its target. Check [LICENSE](LICENSE) and the generated `NOTICES.txt` before redistribution. The upstream libraries have separate terms.

## Release probe

From a [moi 0.61.0 or later](https://github.com/moi-meta/moi/blob/main/docs/testing.md#testing-an-app) checkout, run `moi test --suite package-probe --source ../moi-mpv`. This builds a temporary release from the local package and runs [the probe](tests/probe/main.moi) with the SDK’s expectations.
