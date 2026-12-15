---
title: "Manual Connection"
slug: "/manual-connection"
description: "Connect to a radio by its IP address when automatic discovery cannot reach it, such as across a VPN or a routed network."
---

Connect to a radio by its IP address when automatic discovery cannot reach it, such as across a VPN or a routed network.

Use **Connect by IP** for:

- A radio on a different VLAN or subnet
- A radio behind a VPN, including a FLEX-8000/Aurora on your tailnet (see [Tailscale Remote Access](./tailscale-remote-access.md))
- Remote access via a public IP with port forwarding (without SmartLink)
- A networked Icom, which is always reached this way (see [Networked Icom](./networked-icom.md))
- A standalone Web-888, including one on your local LAN (see [KiwiSDR and Web-888](./kiwisdr-and-web-888.md))
- An SDRplay nRSP-ST for direct IQ Lite reception (see [SDRplay nRSP-ST](./nrsp-st.md))

## Setup

<img src="/img/screens/connect-by-ip-card.png" width="912" alt="Connect to a radio manual form with Connection name above the radio family, host and source path, and Save connection beside Connect by IP." />

*The saved manual connection form, with a documentation address typed in.*

1. Open **File → Connect to Radio...** and select the destination location.
2. Choose **+ Add radio by IP**.

The **Radio IP address** group starts with two rows:

| Row | What to enter |
|-----|---------------|
| **Radio type:** | The radio family to connect: **FlexRadio**, **Hermes-Lite 2**, **ANAN-G2**, **Icom (network)**, **Web-888**, **SDRplay nRSP-ST** or **RTL-SDR (USB)**. Only this family is contacted. |
| **Radio IP:** | The IP address or host name, for example `10.0.0.25`. |

**RTL-SDR (USB)** appears only in builds that include the RTL-SDR backend. Choosing **Icom (network)** adds its connection rows. **ANAN-G2** shows a pointer to **Settings → Radio Setup... → Radio → ANAN Front End**, where its receive options are configured before connecting; see [Networked Icom](./networked-icom.md) and [ANAN-G2](./anan-g2.md). For every family's status, see [Supported Radios](./supported-radios.md).

Choosing **SDRplay nRSP-ST** adds optional **Username:** and **Password:**
fields for the radio's streaming account. The password is not saved. See
[SDRplay nRSP-ST](./nrsp-st.md) for authentication and control permissions.

## Using Connect by IP

On iPad, choose the radio type and use **Next** and **Previous** to move
between fields with the keyboard open. **Done** closes the keyboard and
leaves the form open. Tap **Connect by IP** when you are ready.

### Connecting to a Web-888

Choose **Web-888**, enter its IP address and HTTP port (usually **8073**),
then enter its user password if needed. Leave the password blank to use the
saved password or connect without one. Select **Connect by IP**. On desktop
you can also press Enter in the password field. The receiver opens directly with one receive slice
and one spectrum/waterfall; no Demo session is needed. Passwords are saved
only in the operating system keychain after an accepted connection.

Leave **Source path** on **Auto**: Web-888 follows the system's network route.
**Use low bandwidth mode** is unavailable for this receiver transport.
Use a numeric IPv4 or IPv6 address in this form; enter the port separately.
The receive tuning range is **1 Hz–30.72 MHz**.
Speaker playback starts with about **360 ms** of buffered audio to smooth
bursty network delivery. This adds a short delay when starting or recovering
an exhausted stream. Audio resumes when the reserve refills.

Band selection updates the waterfall view. Dragging or zooming the waterfall
changes its displayed center/span independently of receive-slice tuning; incoming
rows retain that requested view. To tune reception, use the slice frequency or
click a signal in the waterfall.

### Connecting to nRSP-ST

Choose **SDRplay nRSP-ST**, enter the receiver address and streaming-account
username and password. This connects directly; no host daemon is required.
See [nRSP-ST](./nrsp-st.md) for receive capabilities and permissions.
Credentials for both receiver families remain session-only in builds without
an operating-system keychain, including the current iPad build.
If a saved IP connection fails during startup, this page retains its saved name and connection context. Choose **‹ Back to Locations** to return to that radio’s Location and select another path or radio. Editing the destination or choosing another connection cancels the startup attempt; a late probe result cannot reconnect the old destination.

Enter an optional **Connection name:** at the top of the form, then choose **Save connection**, beside **Connect by IP**, to save without connecting. **Edit connection**, under **Connection settings** on the selected radio, restores its host, radio family, source interface, Icom settings and low bandwidth preference for editing. Signing in to a saved Icom by IP keeps its connection name and tab in that Location. A different network user, control port or source path can have its own saved connection. A saved connection stays visible while offline. An address is a saved locator; it is not proof that the same physical radio is still there.


### Connecting to a FlexRadio

1. Set **Radio type:** to **FlexRadio**.
2. Enter the radio's IP address in **Radio IP:**.
3. Click **Connect by IP**. AetherSDR probes the radio on TCP 4992.
4. If the probe fails, the panel shows the reason. **Network Diagnostics**, beside the button, helps you check the path.

If your VPN creates more than one active network adapter, open **Advanced: choose the VPN source path** and pick the **Source path:**. Most users can leave this on Auto. The list matches the address you entered: an IPv6 radio address lists this PC's IPv6 addresses, and an IPv4 address or a host name lists its IPv4 addresses. If a host name turns out to have only IPv6 addresses, Connect uses the IPv6 address of the adapter you picked.

### Port forwarding (FlexRadio remote access)

For FlexRadio remote access without SmartLink, forward these ports on your router:
- **TCP 4992** → radio's LAN IP (command channel)
- **UDP 4991** → radio's LAN IP (VITA-49 audio/spectrum)

Then enter your public IP in **Radio IP:**.

For a networked Icom behind NAT, see the **Icom ports:** row on [Networked Icom](./networked-icom.md).

### Slower links

**Use low bandwidth mode** is under **Connection options for slower links**. **Enable adaptive frame-rate throttle** is under **Startup and connection preferences**. See [Low Bandwidth Connections](./low-bandwidth-connections.md).

### Auto-reconnect

If a FlexRadio connection drops unexpectedly, AetherSDR retries every five seconds. During a radio reboot, **Connection refused** can appear until the radio's command service is ready. The retries continue in the same running app. If an explicitly selected source interface is unavailable, AetherSDR keeps retrying that source instead of switching interfaces. Disconnecting deliberately stops these retries.

Connect by IP remembers the radio type you chose and the addresses you have used. With **Connect to last radio on start up** checked, AetherSDR reconnects to the last radio on the next launch. If startup auto-connect gives up, the Connect to Radio window opens again.

## Reference

### Connect by IP compared with SmartLink

This comparison applies to FlexRadio. Other radio families do not use SmartLink.

| Feature | Connect by IP | SmartLink |
|---------|---------------|-----------|
| Authentication | None | FlexRadio account |
| Port forwarding | TCP 4992 + UDP 4991 | TCP 4994 + UDP 4993 |
| TLS encryption | No | Yes |
| NAT traversal | No (needs a static IP or port forward) | Built-in |
| FlexRadio account | Not required | Required (SmartSDR+) |

See [SmartLink Setup](./smartlink-setup.md).

## Troubleshooting

### A Web-888 connection fails

Check the receiver's IP address and HTTP port, then check its user password.
An admin password is not needed. If a saved password is outdated, type the
current user password into the form and reconnect. Keep **Source path** on
**Auto**. The FlexRadio ports and MTU advice below do not apply to this
WebSocket receive stream.

To remove a saved password, enter the receiver's address and port, then click
**Forget** beside the password field. This clears that endpoint's saved and
session password without disconnecting an active receiver. Leave the field
blank on your next connection if the receiver no longer requires a password.

### The FlexRadio probe fails

AetherSDR could not reach the radio on TCP 4992. The panel shows the reason.

1. Check that **Radio type:** matches the radio; only that family is probed.
2. Click **Network Diagnostics** beside the button to check the path.
3. For access from outside your network, check that TCP 4992 and UDP 4991 are forwarded to the radio's LAN IP.

### A FlexRadio connection fails over a VPN with several network adapters

AetherSDR may be using the wrong adapter to reach the radio.

1. Open **Advanced: choose the VPN source path**.
2. Pick the VPN's adapter in **Source path:** and connect again.

### FlexRadio audio works over a VPN, but the spectrum and waterfall stay empty

Spectrum and waterfall packets are larger than the tunnel allows, so they are dropped while the smaller audio packets get through.

1. Lower **Network MTU**; see [Low Bandwidth Connections](./low-bandwidth-connections.md).

## Additional receivers (experimental station build)

The multi-radio station development build adds **File → Additional receivers…**.
Open this dock and choose **Add receiver…** to connect a receiver without
replacing the primary radio. Select its radio type and enter its address and
credentials in the normal connection form. Up to two additional receiver panels
can remain alongside the main radio's display.

Each panel owns its waterfalls, receive slices, frequency, mode and filter
edges. Selecting a slice or clicking its spectrum affects that receiver only.
If a waterfall is removed or replaced, its pending tuning gestures are discarded
so they cannot change a replacement waterfall's slices. Removing a receiver also
discards its pending display updates.
Use the panel's close button to disconnect and remove it. Closing the dock only
hides it; its receivers continue running until removed or AetherSDR exits.

If a receiver disconnects or its connection fails, click **Reconnect…** in that
panel. Confirm its original radio type, address and port in the fresh connection
form, then connect. Saved credentials remain available through the normal
password store; you can enter a corrected password if needed. This keeps the
same panel and listening selection, and other receivers keep running. To change
to a different receiver, remove the panel and use **Add receiver…**. Reconnect is
unavailable while connected or while an attempt is in progress.

Extra waterfalls start with the primary display's current appearance. Their
display adjustments stay local for the life of each waterfall and do not change
the primary display or another receiver. These extra display preferences are
not yet saved across removal or restart.

Use **Listen to:** to choose **Primary radio**, one additional receiver, or
**Off**. Only that radio feeds the main speaker route; changing the selection
discards queued audio from the previous choice. Removing the selected receiver
sets the selector to **Off**. The status reads **Monitoring off** until you
select another source. Adding a receiver does not change the selection.
The existing **PC Audio** switch must also be on; choosing a radio does not turn
it on. Decoder/recording feeds keep their own radio source. A selected additional
receiver can play while the primary radio is disconnected; primary reconnects
do not restart that receiver's speaker output. Losing the selected receiver or
choosing Off releases the live receiver's speaker output. The speaker DSP
controls remain shared. An intentional local recording/preview playback can
still use the shared output while live reception is Off.

For the Icom/Web-888/nRSP-ST station, connect the **Icom as the primary radio**,
then add the two SDRs here. Opening Additional receivers initially disables
software transmit. Check **Allow transmit on primary radio** to designate the
connected primary radio; checking it does not transmit. Its normal transmit
controls and interlocks still apply. Disconnecting clears this permission;
reconnecting requires a fresh selection. Hiding the dock does not change it.

Additional sessions are receive-only at the transmit engine, including keyboard,
CAT and queued input paths. Selecting a receiver or changing **Listen to:**
does not move the transmit designation. Unchecking permission stops local TX
and invalidates queued keying/audio. This does not disable the radio's physical
PTT, front-panel controls or other clients. If the stop is not confirmed,
the existing recovery interlock remains closed; reconnect before transmitting
again rather than treating the permission checkbox as a stop acknowledgment.
When the primary reports transmission, the station pauses its local receive
audio and decoder feeds for all three radios. Connections and waterfalls stay
running. Queued receive audio and incomplete Web-888 decoder periods are
discarded. The station waits for confirmed receive status before resuming;
releasing a button or losing the connection does not confirm that transmission
has stopped. The dock displays this waiting state. A resumed decoder stream
starts a fresh segment; timed Web-888 jobs also need a fresh verified clock
anchor. This does not enable timed decoding on unqualified firmware.
This waiting state still applies if the primary disconnects during transmission;
the independent speaker lifecycle does not bypass it.

This is local audio/data muting, not RF protection, and cannot mute samples
already sent to a speaker device or another program. Keep the hardware receive
cutoff in your antenna arrangement. Icom Ethernet operation and transmit-status
timing in a three-radio station have not yet been hardware validated.

## Station radio bar and per-radio setup

In the experimental station build, connect the IC-7300MK2 as the primary radio,
then use **File → Additional receivers… → Add receiver…** for the Web888 and
nRSP-ST. Up to two additional connections may be open. They may be different
radio types or two instances of the same type; each keeps its own endpoint,
credentials, slices and setup window.

Additional receivers appear in the top radio bar with their endpoint and **RX
only** label. Click one to reveal its receiver panel without disconnecting the
others. Right-click a radio (or focus its tab and use the keyboard context-menu
key) for **Add slice**, **Add waterfall**, **Listen to this radio**, and **Radio
setup…**. Unavailable slice/waterfall actions stay dimmed. The receiver makes the
final capacity decision; a refusal is displayed in its panel.

**Radio Setup** includes a **Radio to configure** selector and **Add independent
receiver…**. Choosing a radio opens that connection's own setup window, even if
another radio has the same model name. Additional receivers expose supported
radio settings; shared PC audio, station callsign/name, controller and transmit
settings belong to the primary workspace. Their setup window closes when its
receiver disconnects. Use **Reconnect…** to reconnect at the original endpoint,
or remove and add a receiver to change the endpoint.

The Icom must be the primary radio in this arrangement. Additional radios remain
receive-only. **Allow transmit on primary radio** explicitly designates the
primary; clicking another tab or selecting its audio never transfers transmit
permission or keys a radio. **Listen to this radio** selects only the audio source;
**PC Audio** must also be enabled by the operator. Exact IC-7300MK2 Ethernet and
physical transmit/receive interruption still require hardware qualification.

The current nRSP-ST backend supplies one slice per connection; its **Add slice**
action is therefore disabled. Icom receiver counts depend on the model. Web888
can request additional slices when its receiver slots are available.

## See also

- [Tailscale Remote Access](./tailscale-remote-access.md)
- [SmartLink Setup](./smartlink-setup.md)
- [Low Bandwidth Connections](./low-bandwidth-connections.md)
- [First Connection](./first-connection.md)
- [Supported Radios](./supported-radios.md)
