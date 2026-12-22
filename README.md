# moi-mpv

Local music and video playback with libmpv, track selection and subtitles.

**6.0.0** for moi 2.0.0-beta.1 · [API reference](https://moi-meta.github.io/moi/v2.0.0-beta.1/#moi-mpv@6.0.0) · [Registry](https://moi-meta.github.io/moi-registry/?package=moi-mpv@6.0.0) · [For moi 1.1](https://github.com/moi-meta/moi-mpv/tree/v5.0.0)

Play local music and video with libmpv. Select audio and subtitle tracks, import playlists and forward keyboard controls on Windows x64, Linux x64, both Mac architectures, Android arm64-v8a and Android x86_64.

**Targets** Windows x64, Linux x64, macOS ARM64 and x64, Android ARM64 and x86-64

The decoder wakes SDL when it publishes a frame. The libmpv version stays at 0.41.0.

## Rounded video and shortcuts

Draw a fitted frame with `(mpv/rounded-video! box 14)`. The radius is in logical units and is clamped to half the smaller picture dimension. The renderer clips the video texture and subtitles together. A zero radius uses the normal rectangular path. The result is a boolean, just like `playback/video!`.

Pass `'windowed` to `mpv/player-keys!` for the F shortcut alone. An unmodified press yields `'fullscreen` from `mpv/player-action`. Typing in a text field and held-key repeats pass without toggling. Use `#t` for full mpv bindings and `#f` for dialogs and other screens.

The [editor metadata](moi-editor.json) ships with this version. Run `moi deps .` in your project to load it in VS Code and Zed.

## Use in a project

Run from the directory containing `moi.json`.

```sh
moi add moi-mpv@6.0.0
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

The resolver installs [moi-playback 0.6.0](https://github.com/moi-meta/moi-playback/releases/tag/v0.6.0). Both plugins use ABI 2 and exchange revision 1 playback tables through `moi_provider_find`.

6.0.0 pins mpv 0.41.0 for every target. Desktop builds use [mpv-prebuilt](https://github.com/jason-yau/mpv-prebuilt/releases/tag/20260906162952). Android uses [libmpvkt](https://github.com/yuroyami/libmpv-kotlin-multiplatform/releases/tag/v0.4.0). Mac bundles include a private libmpv in `Contents/Frameworks` and use Core Audio. Linux needs a [Linux-capable moi checkout](https://github.com/moi-meta/moi/blob/main/docs/linux.md) and the system dependencies listed there. The application ships its own libmpv and uses PulseAudio (including PipeWire’s PulseAudio server) or ALSA. The desktop builds omit Lua scripting and script-based overlays.

## Upgrading from mpv

Use your earlier SDK to remove the old dependency with `moi remove mpv`, then switch to SDK 2.0.0-beta.1 and add `moi-mpv@6.0.0`. In `.moi` source replace the `mpv` import with `moi-mpv:mpv` to keep existing calls. Scheme libraries can use `(prefix (moi-mpv) mpv/)`. Existing 2.x archives and tags remain available.

Version 3 registers `moi.playback` and looks up `moi.playback.host` using [ABI 2](https://github.com/moi-meta/moi/blob/main/docs/plugins.md#versioned-providers). Both [tables](https://github.com/moi-meta/moi/blob/main/platforms/shared/include/moi_playback.h) use revision 1. The Scheme exports are unchanged. Only one playback provider can be installed in an app.

Run `moi publish . --output out` to validate and package the source locally. The first app build downloads the pinned headers and libraries for its target. Check [LICENSE](LICENSE) and the generated `NOTICES.txt` before redistribution. The upstream libraries have separate terms.

## Release probe

From a [moi 2.0.0-beta.1](https://github.com/moi-meta/moi/blob/v2.0.0-beta.1/docs/testing.md#testing-an-app) checkout, run `moi test --suite package-probe --source ../moi-mpv`. This builds a temporary release from the local package and runs [the probe](tests/probe/main.moi) with the SDK’s expectations.

## Public API

Select a call for its parameters, return value, examples and source. For local help use `moi api list moi-mpv`.

### `moi-mpv`

`(import moi-mpv:mpv)`

| Call | Purpose |
| --- | --- |
| [`(mpv/attach-subtitle! path)`](https://moi-meta.github.io/moi/v2.0.0-beta.1/#moi-mpv@6.0.0/attach-subtitle!) | Load an external subtitle file from an absolute local path. |
| [`(mpv/audio-track)`](https://moi-meta.github.io/moi/v2.0.0-beta.1/#moi-mpv@6.0.0/audio-track) | Read the currently selected audio track ID. |
| [`(mpv/audio-tracks)`](https://moi-meta.github.io/moi/v2.0.0-beta.1/#moi-mpv@6.0.0/audio-tracks) | List audio tracks in the loaded media. Use the ID of an entry to switch tracks. |
| [`(mpv/choose-folder!)`](https://moi-meta.github.io/moi/v2.0.0-beta.1/#moi-mpv@6.0.0/choose-folder!) | Request Android folder access for resolving nearby files. Poll folder-result afterward. |
| [`(mpv/folder-result)`](https://moi-meta.github.io/moi/v2.0.0-beta.1/#moi-mpv@6.0.0/folder-result) | Poll the Android folder permission request. |
| [`(mpv/movie-hash path)`](https://moi-meta.github.io/moi/v2.0.0-beta.1/#moi-mpv@6.0.0/movie-hash) | Compute a movie file hash for subtitle matching. Use a worker for file access. |
| [`(mpv/pick! kind)`](https://moi-meta.github.io/moi/v2.0.0-beta.1/#moi-mpv@6.0.0/pick!) | Open the picker for 'playlist, 'save or 'subtitle. Read the result with playback/selection. |
| [`(mpv/player-action)`](https://moi-meta.github.io/moi/v2.0.0-beta.1/#moi-mpv@6.0.0/player-action) | Poll the next player action that the application should handle. |
| [`(mpv/player-keys! enabled?)`](https://moi-meta.github.io/moi/v2.0.0-beta.1/#moi-mpv@6.0.0/player-keys!) | Use #t for mpv bindings, 'windowed for the F shortcut alone or #f for dialogs. Read the fullscreen request with player-action. |
| [`(mpv/player-level)`](https://moi-meta.github.io/moi/v2.0.0-beta.1/#moi-mpv@6.0.0/player-level) | Read the current player volume after keyboard or app changes. |
| [`(mpv/player-muted?)`](https://moi-meta.github.io/moi/v2.0.0-beta.1/#moi-mpv@6.0.0/player-muted%3F) | Check whether player audio is muted. |
| [`(mpv/player-rate)`](https://moi-meta.github.io/moi/v2.0.0-beta.1/#moi-mpv@6.0.0/player-rate) | Read the playback speed multiplier. |
| [`(mpv/quit!)`](https://moi-meta.github.io/moi/v2.0.0-beta.1/#moi-mpv@6.0.0/quit!) | Request application exit through the native player host. |
| [`(mpv/read-document path)`](https://moi-meta.github.io/moi/v2.0.0-beta.1/#moi-mpv@6.0.0/read-document) | Read up to 4 MiB from a selected document. Use a worker for provider access. |
| [`(mpv/relative-document path name)`](https://moi-meta.github.io/moi/v2.0.0-beta.1/#moi-mpv@6.0.0/relative-document) | Resolve a filename relative to another document, such as a subtitle beside a video. |
| [`(mpv/retain-document! path)`](https://moi-meta.github.io/moi/v2.0.0-beta.1/#moi-mpv@6.0.0/retain-document!) | Request persistent access to a selected Android document. Windows paths need no grant. |
| [`(mpv/rounded-video! box radius)`](https://moi-meta.github.io/moi/v2.0.0-beta.1/#moi-mpv@6.0.0/rounded-video!) | Draw a fitted frame in an absolute viewport box, clipping video and subtitles to a nonnegative corner radius in logical units. Use zero for square corners. |
| [`(mpv/select-audio! id)`](https://moi-meta.github.io/moi/v2.0.0-beta.1/#moi-mpv@6.0.0/select-audio!) | Select an audio stream by the ID returned by audio-tracks. |
| [`(mpv/select-subtitle! id)`](https://moi-meta.github.io/moi/v2.0.0-beta.1/#moi-mpv@6.0.0/select-subtitle!) | Select a subtitle track by ID or pass -1 to turn subtitles off. |
| [`(mpv/set-player-muted! mute?)`](https://moi-meta.github.io/moi/v2.0.0-beta.1/#moi-mpv@6.0.0/set-player-muted!) | Mute or unmute audio while retaining the volume setting. |
| [`(mpv/subtitle-track)`](https://moi-meta.github.io/moi/v2.0.0-beta.1/#moi-mpv@6.0.0/subtitle-track) | Read the currently selected subtitle track ID. |
| [`(mpv/subtitle-tracks)`](https://moi-meta.github.io/moi/v2.0.0-beta.1/#moi-mpv@6.0.0/subtitle-tracks) | List subtitle tracks, including external tracks loaded by the player. |
| [`(mpv/toggle-on-top!)`](https://moi-meta.github.io/moi/v2.0.0-beta.1/#moi-mpv@6.0.0/toggle-on-top!) | Toggle the player window's always-on-top setting where supported. |
| [`(mpv/write-document! path bytes)`](https://moi-meta.github.io/moi/v2.0.0-beta.1/#moi-mpv@6.0.0/write-document!) | Write a bytevector of 1 byte to 4 MiB to a selected document. |
