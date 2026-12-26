# Audio Basics

This page explains a few common audio terms used elsewhere in this
project. It is a vocabulary guide only: it does not choose a memory
layout or an API.

## Glossary

- **Sample**: a single numeric value for one channel at one instant in
  time. A mono signal has one sample per instant; a stereo signal has two.
- **Channel**: one independent audio stream. Stereo audio has two
  channels, usually called left and right.
- **Frame**: the set of samples for all channels at one instant in time.
  One frame of stereo audio contains two samples, one per channel.
- **Sample rate**: the number of frames per second, measured in hertz
  (Hz). A sample rate of 48000 Hz means 48000 frames are captured or
  played each second.

## Stereo example

The table below shows three frames of made-up stereo data. Each frame has
a left value and a right value, so three frames hold six scalar values.

| Frame | Left | Right |
| ----- | ---- | ----- |
| 0     | 0.10 | 0.20  |
| 1     | 0.15 | 0.25  |
| 2     | 0.12 | 0.22  |

- Frame count: 3
- Channels per frame: 2
- Total scalar values: 3 x 2 = 6

## Duration from frame count and sample rate

To find the duration of a buffer, divide the number of frames by the
sample rate:

```
duration_seconds = frame_count / sample_rate
```

For example, 3 frames at a sample rate of 48000 Hz last
3 / 48000 = 0.0000625 seconds.
