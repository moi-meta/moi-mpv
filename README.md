# mpv for moi

Play local music and video with libmpv. Select audio and subtitle tracks, import playlists and forward keyboard controls on Windows x64, Android arm64-v8a and Android x86_64.

```sh
moi add mpv@2.0.0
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

## Upgrading from 1.0.0

Version 2 requires moi 0.36.0 through 0.x. It uses the public [playback provider API](https://github.com/moi-meta/moi/blob/v0.36.0/native/moi_playback.h). The Scheme exports and pinned upstream binary versions are unchanged. Only one playback provider can be installed in an app.

Run `moi publish . --output out` to validate and package the source locally. The first app build downloads the pinned headers and libraries for its target. Check [LICENSE](LICENSE) and the generated `NOTICES.txt` before redistribution. The upstream libraries have separate terms.
