# ADR-000280: Video export: recording profiles, a checked video and a standalone presentation package

**Status:** ACCEPTED
**Date:** 2026-11-29
**Request:** REQ-CHAT-20261128-042
**Requirements:** `docs/requirements/automation.md` RES-DEMO-020.

**Builds on:**
- ADR-000246 (the voiced video assembled by `ffmpeg`, run by the application);
- ADR-000252 (the frame clock and the reproduction record).

## Context

Prompt 29 asks for MP4/H.264 export with high-quality settings, configurable
rate, resolution and sound, and for recording profiles (preview, standard, high
quality, presentation, high resolution). The profiles must control resolution,
frame rate, bitrate or quality factor, encoding quality, antialiasing and
rendering quality. 1080p is the minimum and 4K is to be investigated. No
resolution or rate may be claimed without validation on the tested hardware.

The prompt also asks for:
- recording diagnostics, and cancellation that does not corrupt the output;
- a manifest per recording;
- a presentation package (video, captions, thumbnail, manifest, result
  summary, screenshots, presenter notes, reproduction instructions) that is
  independent of the live session.

The application already ran `ffmpeg` with fixed settings (CRF 20, preset
medium, AAC 160 kbit/s) and recorded the window at the size it had.

## Decision

**Keep ffmpeg as an external program.** It is found on the PATH or named by
`RESONANT_FFMPEG`, and `ffprobe` is used beside it. Nothing is bundled and no
encoding library is linked. A missing encoder stays a stated result.

**Encoder settings as data.** `EncoderSettings` holds the quality factor or a
target bitrate (with a maximum of 1.5 times the target and a buffer of twice
it), the x264 preset and the sound's bitrate. It is validated, and
`planVideo` turns it into arguments. The defaults are the earlier fixed ones,
so earlier recordings are unchanged.

**Five profiles in the core.** `RecordingProfile` sets the size, rate,
encoder, MSAA samples, rendering quality (the volume's ray samples), clock and
composition. The profiles meant for an audience are 1080p and on the frame
clock; `high-resolution` is 4K and `preview` is 720p on the wall clock. A
profile applies its settings at once, and single settings (setters, command
line options) change them afterwards.

**The picture is rendered at its size, never scaled up.** A recording with a
size makes the window that size for the run and gives the size back
afterwards. A window that cannot get that size is reported, and the frames
keep the window's real size.

**Antialiasing is fixed when the window opens.** MSAA belongs to the
viewport's OpenGL format, so changing it means a new context. The command
line sets it before the window exists (`render::setViewportSamples`). Demo
Studio cannot change it, and the run records both the requested and the
actual sample count rather than pretending.

**Checked, not claimed.** After the encoder finishes, `ffprobe` reads the
file's streams. The codec, size, rate, duration and sound are compared with
the plan and the result goes into the manifest. The documentation lists a
profile as working only where that check passed on a named machine.

**Diagnostics in one place.** `DemoController::RecordingStatus` holds the
frame, the target estimate, the picture's and wall-clock times, the simulated
time, the drawing time, the encoding fraction, the bytes and the errors. It is
updated per frame and per encoder progress line (`-progress pipe:1`, parsed
in the core), and shown by Demo Studio and the command line. On the frame
clock, Demo Studio shows no wall-clock figure while frames are taken: it can
be in the picture.

**No corrupt video under its name.** The encoder writes
`<id>.partial.mp4`, which is renamed when it succeeds and removed when it is
stopped or fails.

**The package is copies.** `writePackage` copies into `package/` the video,
subtitles, a thumbnail, screenshots, exports and presenter notes, and writes
`results.md`, `REPRODUCE.md` and `presentation.json` from core functions over
the run manifest. It records itself in the run manifest and copies that last.
It refers to nothing outside itself.

## Consequences

- One command records with a profile, checks the result and writes a package
  that can be archived or sent.
- 4K and every other profile are claimed only as far as the validation table
  records. Rendering and encoding 4K take several times longer than 1080p.
- Antialiasing chosen in Demo Studio has no effect until the next start; this
  is said in the panel's tooltip and recorded in the manifest.
- The package doubles the disk use of a recording (copies, not links), which
  is what makes it independent.

## Alternatives considered

- **Linking libavcodec**: rejected. It is a bundled dependency the request
  says to avoid, plus a licensing burden; the external program does the same.
- **Scaling a smaller window up to 1080p or 4K**: rejected. It would claim a
  resolution that was not rendered.
- **Recreating the viewport to change antialiasing at run time**: rejected
  for now. The GL resources of every layer would have to be rebuilt.
- **A zip archive**: not done. A folder is a package that every system opens.
  Zipping it is left to the user's tools and is stated.
