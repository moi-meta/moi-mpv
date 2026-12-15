# mpv for moi

Play local music and video with libmpv. Select audio and subtitle tracks, import playlists and forward keyboard controls on Windows x64, Linux x64, Android arm64-v8a and Android x86_64.

```sh
moi add mpv@2.1.0
```

```scheme
(import
  (prefix (moi playback) playback/)
  (prefix (mpv) mpv/))

;; After loading a file
(mpv/audio-tracks)
(mpv/subtitle-tracks)
```

The plugin provides playback for the whole application. Load and display files through `(moi playback)`. Use `(mpv)` for tracks, playlists and shortcuts. See [Sona](https://github.com/moi-meta/moi/tree/main/examples/sona) and the [services guide](https://github.com/moi-meta/moi/blob/main/docs/services.md).

## Supported engines

Use the moi 0.40.0 checkout or a newer 0.x SDK for this package. The 0.39.0 release and earlier SDKs cannot parse a Linux target. For moi 0.36.0 through 0.39.0, use `moi add mpv@2.0.0` on Windows and Android.

2.1.0 pins mpv 0.41.0 for every target. Desktop builds use [mpv-prebuilt](https://github.com/jason-yau/mpv-prebuilt/releases/tag/20260906162952). Android uses [libmpvkt](https://github.com/yuroyami/libmpv-kotlin-multiplatform/releases/tag/v0.3.0). Linux needs a [Linux-capable moi checkout](https://github.com/moi-meta/moi/blob/main/docs/linux.md) and the system dependencies listed there. The application ships its own libmpv and uses PulseAudio (including PipeWire’s PulseAudio server) or ALSA. The desktop builds omit Lua scripting and script-based overlays.

## Upgrading from 1.0.0

Version 2 uses the public [playback provider API](https://github.com/moi-meta/moi/blob/v0.36.0/native/moi_playback.h). The Scheme exports are unchanged. Only one playback provider can be installed in an app.

Run `moi publish . --output out` to validate and package the source locally. The first app build downloads the pinned headers and libraries for its target. Check [LICENSE](LICENSE) and the generated `NOTICES.txt` before redistribution. The upstream libraries have separate terms.
