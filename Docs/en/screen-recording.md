# Screen recording

Since version 1.4.3, Uptooda can record your screen using DirectX or FFmpeg. Choose a backend in **Settings → Screen Recording**.

![Screen Recording dialog with DirectX, microphone and speaker options, and monitor selection](Pics/screen_recording.png)

## DirectX

DirectX requires Windows 8 or later. By default, Uptooda encodes video with H.264 and audio with AAC.

Under **Audio source**, select an output device such as your speakers to record system audio. You can select several devices at once, for example your speakers and microphone, to record a demonstration with narration.

## FFmpeg

We recommend FFmpeg 7 or later.

1. Download and extract [FFmpeg Essentials for 64-bit Windows](https://www.gyan.dev/ffmpeg/builds/). For Windows 7, see the [32-bit and 64-bit builds](https://github.com/kusaanko/FFmpeg-Auto-Build/releases).
2. In **Settings → Screen Recording**, select **FFmpeg** and enter the path to `ffmpeg.exe`. Alternatively, add the folder containing `ffmpeg.exe` to the `PATH` environment variable.
3. To record system audio, install the ShareX virtual recording devices with [Recorder-devices-setup.exe](https://svistunov.dev/files/Recorder-devices-setup.exe). Then select **virtual-audio-capturer** under **Audio source**.

If **virtual-audio-capturer** is missing from the list, check that Uptooda and Windows are both 32-bit or both 64-bit.

The **ddagrab** video source uses the Desktop Duplication API and requires FFmpeg 6 or later and Windows 8 or later.
