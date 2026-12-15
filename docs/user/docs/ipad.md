---
title: "iPad (experimental)"
slug: "/ipad"
description: "Use the local development iPad build with touch controls and direct network radio connections."
status: "Experimental"
applies_to: ["Network radios", "Demo"]
platforms: ["iPadOS"]
---

:::info[Status]

**Status:** Experimental · **Applies to:** Network radios, Demo · **Platforms:** iPadOS

:::

The iPad target runs the radio engine on the iPad and connects directly to your
network radio. It is a local Xcode development build. A display client for a
hosted AetherSDR instance is not included.

## Requirements

- iPadOS 18 or later, and an app built and signed in Xcode.
- Local Network permission and a network route to the radio.
- Keep AetherSDR in the foreground. Background radio/audio operation is not supported.

## Setup

1. Run the development build from Xcode and allow **Local Network** access.
2. Tap **Connect → + Add radio by IP**.
3. Choose your radio type, enter its address, and connect.
4. To explore without hardware, choose **Simulator (not on the air)** and tap **Connect**.

If the radio list is open, tap **Back to Locations** to find **+ Add radio by IP**.
Choose the radio type first so the form shows the right fields.

Tap a field to open the keyboard. **Previous** and **Next** move between the
visible text and number fields. For example, on Icom, tap **Next** from the IP
address to enter the username, then again to enter the password. **Return**
also advances or finishes the last field. **Done** dismisses the keyboard and
keeps your entries in the form.

Swipe inside the form to see the other options. The panel stays in place.
Tap **Save connection** to save without connecting, or **Connect by IP** to
try the radio. These actions stay available above the docked keyboard.

Automatic discovery on physical iPads requires Apple's multicast entitlement
in the signed app. Direct-IP connections do not require that discovery entitlement.
For password-protected receivers, enter the password and connect successfully
once to save it in the iPad Keychain. Afterward, use **Connect** on the saved
radio. Leave the password field blank when editing to reuse the stored
password. For nRSP-ST, the saved streaming username selects which password
Keychain supplies.

## Using the touch controls

| Control | Action |
| --- | --- |
| Frequency display | Enter MHz on the keypad and tap **Tune** |
| **RX** selector | Choose the receiver controlled by the toolbar |
| Mode selector | Change the selected receiver’s mode |
| **−** / **+** | Tune by the step shown between the buttons |
| **Mute** | Mute the selected receiver |
| **Lock** | Prevent frequency and band changes from the toolbar |
| **Band** | Choose a band for the active receiver |
| **Filter** | Choose a receive filter preset or adjust the low and high cuts where supported |
| **Audio** | Check the monitor source and output, adjust receiver gain and AGC threshold, record or play audio, or close a receiver |
| **Aether DSP** | Select NR2, RN2, NR4, NNR or MNR, open **NR4 settings** or use **Full settings** |
| **Copy Assist** | Show or hide the received-speech transcript |
| **Receivers** | Add independent radios and select which one you hear |
| **More** | Open **Radio Setup** or **All controls**. Tap **More** again to dismiss the desktop controls |

Drag the shaded slice, either edge, or the matching area of the waterfall
to tune in **1 kHz** steps. Both filter cuts stay fixed relative to the
tuned frequency. When zoomed out, use the grip with two arrows just below
the frequency scale. When zoomed in, the bracket marks the width you can grab.

Hold the slice at the side of the display to continue tuning. Drag empty
space to pan the view. For finer adjustment, tap the step between **−** and
**+**, choose a smaller value and tap either button.

Open **Filter** to change the passband. Tap a preset or use **−50 Hz** and
**+50 Hz** beside **Low cut** or **High cut**. Radios with fixed filters
offer their own presets. You can leave the pane open while tuning.

The tool pane opens beside the waterfall in landscape and below it in
portrait. Tap another tool to switch panes. Tap the active tool or **Close**
to return to the full spectrum. **Close receiver** in **Audio** removes the
selected receive slice. Use the **× Close** at the top to dismiss the pane
and keep the receiver open.

Spread two fingers on the spectrum to narrow the visible frequency range.
Pinch them together to widen it. The frequency between your fingers stays in
place as you zoom. The header shows the active Aether DSP method. NR4
settings stay open when you rotate the iPad. **Full settings** and
**Radio Setup** open larger windows with their own **Close** buttons.
NR2 may show an FFT optimization window the first time it is enabled.
Let it finish to cache the result. The demo radio does not echo tuning-step
changes.

## Using the iPad microphone

iPadOS asks for microphone access the first time you select **Receivers →
Allow transmit on primary radio** or start a live AetherTX audio test.
Both **REC** controls and **TONE** use the microphone input stream. A local
test can run without enabling transmission. Switching to DAX TX or RADE
ends the local voice test.

Tap **REC** again to stop and hear the processed sample. A new recording
replaces the previous clip. **PLAY** becomes available when recording
finishes. The clip stays in memory, and replay leaves the microphone off.

Listening, recording received audio, and using Copy Assist do not need
microphone access. To change a previous choice, open **Settings → Privacy &
Security → Microphone** on the iPad and change access for AetherSDR.

## Using speech recognition

Tap **Copy Assist → Settings** and select a Whisper model. The model
downloads on first use. Tiny and Base are useful starting points for
evaluating performance. Recognition runs locally with Metal acceleration
when available. Model downloads need internet access.

Tap **Start** to begin transcription. **Adjust** opens the buffer,
sensitivity, silence duration and text controls. Tap **Adjust** again to
make more space for the transcript. **Clear** removes the text.

**Hide** or switching tools leaves transcription enabled. A dot on **Copy Assist** indicates that it is enabled. Open **Copy Assist** and tap **Stop**
to stop processing. Disconnecting also stops transcription.

ONNX VAD, speaker labels, sherpa speech models, DeepFilterNet and NVIDIA BNR
are not included in this initial target. See [Copy Assist](./copy-assist.md)
for the shared speech controls and [DSP Noise Mitigation](./dsp-noise-mitigation.md)
for the algorithms.

## Troubleshooting

### The radio does not appear

1. Check **Settings → Privacy & Security → Local Network** on the iPad.
2. Tap **Connect → + Add radio by IP** and enter the radio address.
3. Verify that the iPad's Wi-Fi network or VPN can reach that address.

### Copy Assist falls behind

1. Select a smaller Whisper model in Copy Assist settings.
2. Check the transcription backlog shown below the transcript.
3. Compare performance on the physical iPad; Simulator speed is not representative.

## See also

- [First Connection](./first-connection.md)
- [Demo Mode](./demo-mode.md)
- [Copy Assist](./copy-assist.md)
- [DSP Noise Mitigation](./dsp-noise-mitigation.md)

## Web-888 and SDRplay nRSP-ST

Open **Connect → + Add radio by IP** and select **Web-888** or **SDRplay nRSP-ST**.
Both receivers connect directly from the iPad. The build includes the native
Web-888 IQ/audio path and nRSP-ST authentication, IQ Lite transport,
decompression and receive DSP. nRSP-ST signature checks use Apple's Security
framework. These receiver paths are receive-only.

The desktop external FT8/FT4/WSPR decoder executables cannot run on iPadOS.
Native in-process decoder integration remains separate work.

Radio Setup places its scrollable category list above the settings in portrait,
and beside them in landscape. Forms retain readable field widths. Narrow
multitasking windows can also scroll horizontally when needed.

## Multiple radios

Tap **Receivers → Add receiver…** to connect up to two additional radios
without disconnecting the primary radio. Select a **Receiver** tab for its
tuning controls and waterfall. Swipe a receiver’s control row horizontally
if needed.

**Listen to** chooses a single radio for speaker audio. **Off** displays
**Monitoring off**. The selected radio must be connected and local audio
must be enabled. **Close** dismisses the pane while keeping additional
radios connected. With **Show the AetherSDR demo simulator** enabled, the
receiver picker includes the built-in demo without rescanning.

Additional receivers cannot transmit. Transmitting on the primary radio requires
explicitly selecting **Allow transmit on primary radio**. Permission clears when
the primary disconnects. Selecting an audio source does not enable transmission.
