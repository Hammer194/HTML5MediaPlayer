# HTML5 Media Player

HTML5 Media Player is an Unreal Engine plugin that enables video playback on the HTML5 platform through the browser's native media capabilities.

The plugin integrates with Unreal Engine's Media Framework. It uses the standard Unreal Engine media workflow, including `MediaPlayer`, `MediaSource`, and media textures, with a custom `UHTML5MediaSource` for HTML5 URLs.

## Features

- Supports both **WebGL** and **WebGPU** rendering backends.
- Uses the browser's native HTML `video` element for video playback and decoding.
- Transfers video frames to Unreal Engine through a GPU texture update/copy path. The plugin does not read video pixels back to CPU memory and then upload them again.
- Supports **2D audio playback** by default.
- Uses Unreal Engine's Media Framework for media playback and texture presentation.
- Supports both **single-threaded** and **multithreaded** HTML5 builds. Multithreaded mode is supported only with `pthread`, `PROXY_TO_PTHREAD`, and `OFFSCREENCANVAS_SUPPORT` enabled.

## Requirements and Compatibility

- Tested with **Unreal Engine 5.3**.
- Tested with the **WASM64** target.
- Tested with **Microsoft Edge** and **Mozilla Firefox**.
- The **official Unreal Engine 5.9 release** and later versions have not been tested.
- Requires an Unreal Engine build with the HTML5 platform support used by your project.

## Select the Rendering Backend

The default backend is **WebGL**.

To switch to WebGPU, open:

```text
Source/HTML5MediaPlayer/HTML5MediaPlayer.Build.cs
```

Find the following setting:

```csharp
bool bIsWebGPU = false;
```

Set it to `true` to use WebGPU:

```csharp
bool bIsWebGPU = true;
```

## Installation

1. Copy the `HTML5MediaPlayer` plugin folder into your project's `Plugins` directory:

   ```text
   YourProject/
   └── Plugins/
       └── HTML5MediaPlayer/
           ├── HTML5MediaPlayer.uplugin
           └── Source/
   ```

2. Enable **HTML5 Media Player** in the Unreal Editor's Plugins window.
3. Select the WebGL or WebGPU backend in `HTML5MediaPlayer.Build.cs`.
4. Rebuild and package the project for HTML5.

## Usage

### 1. Create an HTML5 Media Source

Create an **HTML5 Media Source** asset in the Content Browser. This asset is backed by `UHTML5MediaSource`, which exposes a `FilePath` property for the media URL.

For example, set **File Path** to:

```text
./Movies/Test.mp4
```

The source returns this path as-is; it does not add a `file://` prefix.

### 2. Place the Video File

Place the video file in a `Movies` directory alongside the generated HTML page:

```text
HTML5/
├── YourProject.html
└── Movies/
    └── Test.mp4
```

The relative URL `./Movies/Test.mp4` is resolved relative to the web page URL.

### 3. Play the Source

Play the source through the standard Unreal Engine Media Framework workflow: open the `UHTML5MediaSource` asset with a `MediaPlayer`, then use the Media Framework to play and display the media texture.

## Audio

2D audio playback is enabled by default. Use `UMediaPlayer::SetNativeVolume` to control its volume.

Legacy audio implementations such as ALAudio do not support Unreal Engine 5's `MediaSoundComponent`. For 3D audio playback, refer to `UHTML5MediaSoundComponent` and the `WITH_HTML5MEDIAPLAYER_AUDIO_IMPL` build definition.

## Limitations

- The media source currently uses URLs, including relative URLs such as `./Movies/Test.mp4` and other URLs accessible to the browser.
- Videos packaged inside Unreal Engine `.pak` files are not supported. Place video files in the HTML5 output directory or host them at a URL accessible to the browser.

## License

This project is licensed under the [MIT License](LICENSE).
