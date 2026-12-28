# Sticky toolkit: first design pass

Downstream only. Keep CrossPoint 2.1.0, its Sticky board profile, and the
pinned FreeInk SDK unchanged. Do not rebase the dirty PaperMono checkout.

## First screen

Keep reading as the default. Give Toolkit one entry. Start with two rows:
**Quick Note** and **Bluetooth**. No separate configuration screen for audio.

- **Quick Note:** Record → Recording (elapsed time and Stop) → Saved on SD.
  Offer **Transcribe** as an explicit action. Show waiting, transcript ready,
  or retry; losing Wi-Fi must not lose the recording. Start with a short test
  note and check the WAV on the Mac before adding any transfer or upload.
- **Bluetooth:** Show saved accessories first, with connection status visible
  in each row. Reuse the stock page-turner bond list and connection state;
  opening the screen does not start a discovery scan or change the radio
  preference. Reconnect for already-bonded remotes is unchanged. Put
  **Inspect BLE device** below the list as a separate, user-started, read-only
  action for the user’s own device. Do not pair or write from Inspect. Reuse
  the stock pairing, button mapping, and forget actions for saved remotes.
- **2048:** Separate experiment after we agree on the two main workflows.

Use CrossPoint's existing header, list rows and Back behavior. One primary
action per screen. No waveform or animated transitions on e-ink.

## What is in this branch

- The old 24 kHz WAV format is extracted from the PaperMono Quick Note flow
  without any upload settings. The helper also accepts the Sticky SDK's
  default 16 kHz. Its 44-byte header needs no heap allocation. Host tests
  cover one-second recordings, the five-minute cap and invalid lengths.
- The current Bluetooth page-turner remains the stock firmware implementation.
  This branch does not enable pairing, scan over the air, or replace the UI.
- Added a Sticky-only capture service. It uses the pinned mic driver and a
  1 KiB sample buffer, streams to a temporary SD file, and only publishes a WAV
  after finalization. No screen calls it yet. Next: wire a test entry and verify
  a 10-second sample from the physical Sticky, then connect the approved UI.
  Do not copy PaperMono-specific pin or channel exceptions into Sticky.
- Do not carry over the old upload client's disabled certificate verification
  or embedded credentials. First establish normal certificate validation and
  provision the user's own endpoint and credentials outside tracked source.
  Test only with synthetic notes and a mock service before sending real audio.

## First hardware check

Once the recorder has a test entry, use a spare or backed-up microSD and turn
Wi-Fi off. Record about 10 seconds of your own speech, stop, and check that the
screen only says Saved after the file closes. Sleep and wake the device, then
shut it down and copy the WAV from the card to the Mac. On the Mac:

```sh
ffprobe -v error -show_entries stream=codec_name,sample_rate,channels:format=duration -of default=noprint_wrappers=1 note.wav
```

Expect PCM signed 16-bit little-endian, 16000 Hz, mono, and roughly the recorded
duration. Listen for gaps, clipping, or silence; then try local transcription
on a copy of the WAV. Keep the original. Neither the host tests nor a UI
simulator can prove that the mic, display, and SD work together on the device.

For design review, use a matching Sticky simulator if available. Compare
Recording/Saved and Saved Accessories before committing to the layouts.
Keep the stock Back and Home gestures; discuss the game swipe area separately
before writing 2048. Do not install firmware or enable Wi-Fi transfer as part
of simulator review.
