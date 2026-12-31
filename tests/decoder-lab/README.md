# Android native playback regressions

These are deterministic source-level probes, not a device or frame-rate benchmark.
They use generated frames, a monotonic test clock, and generated PCM/silence.

- `clock.c` includes the actual player controller. Build it using the C compile
  command for `ff_ffplay.c` (including the Android floating-point flags) and
  section garbage collection. Run it as a Bionic arm64 executable with a device
  or QEMU user mode. A missing timestamp after seeking to 15 s must return the
  seek position, and paused media time must not advance with wall time.
- `audio-entry-boundary.c` and `audio-entry-rates.c` call the actual
  `audio_decode_frame` function. Build using the same C compile flags and
  headers. Link the Android arm64 static SoundTouch, avcodec, swresample, and
  avutil libraries built for this configuration, the C++ runtime, `-lm -ldl`,
  and `-Wl,--gc-sections`. The normal audio sink, frame source and wall clock
  are controlled. With the two executables called `boundary` and `rates`:

  ```sh
  qemu-aarch64 ./boundary > boundary.log
  qemu-aarch64 ./rates > rates.log
  python3 tests/decoder-lab/verify-audio-output.py boundary.log rates.log
  ```

  A paired mono/stereo, 44.1/48 kHz, six-speed matrix checks checksums and
  frame counts. The direct 1x path may not allocate a stretch buffer. The seek
  and return-to-unity boundaries discard buffered samples, but a continuous
  speed change on the same timeline must retain the history. These probes do
  not measure hardware lip sync, output-device latency, or lossless EOS flush.
- `stretch-epoch.cpp` exercises the SoundTouch wrapper directly and checks
  that silent input on a new timeline does not emit old synthetic sample data.
- `probe.c` and `geometry-race.c` use the bundled FFmpeg 4.4.8 and the real
  configuration header to exercise one-axis resolution changes and snapshots.
  Generate local inputs with `bash tests/decoder-lab/make-fixtures.sh ./fixtures`.
  Compile against the checkout root and FFmpeg includes, linking avformat,
  avcodec and avutil (and any dependencies of your configured FFmpeg).
  For `probe`, pass two fixture paths and the expected change flag (0 for the
  same dimensions, 1 for width-only, height-only, or both). For the concurrent
  probe pass `avc-320x180-high.mp4` and `avc-480x180-high.mp4`. These are not
  executions on a vendor MediaCodec/Surface.
- `make-4k.sh`, `frames.c` and `threads.c` are optional fixture/measurement tools.
  They do not establish 4K playback performance on any particular device.
