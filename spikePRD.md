# AirPods Hotkey Switcher - One-Page Spec + Spike Plan

> Goal and checks only. Not a PRD. Everything not listed here is a non-goal.

## Goal (one sentence)

Press a hotkey on the Windows laptop and the AirPods' audio switches between the laptop and the iPhone, while the AirPods are paired to both.

## Behavior per case

| Situation when hotkey is pressed | Expected result |
| --- | --- |
| AirPods connected to iPhone, laptop not connected | AirPods connect to laptop; laptop audio routes to them |
| AirPods connected to laptop | Laptop disconnects; iPhone reclaims the AirPods on next playback |
| AirPods in the case / off | Clear failure signal (no silent no-op) |
| AirPods out of range | Clear failure signal within a few seconds |
| AirPods not paired to the laptop | Clear failure telling me to pair first |

## Acceptance checks (run by hand, pass/fail)

1. **Pull to laptop.** Play music on the iPhone through the AirPods. Trigger the switch. Music stops on the iPhone and the AirPods connect to the laptop within 5 seconds.
2. **Audio actually routes.** After the pull, play a YouTube video on the laptop. Audio comes through the AirPods, not the laptop speakers.
3. **Push back to iPhone.** Trigger the switch again. Laptop releases the AirPods, and they are free for the iPhone to reclaim.
4. **In-case failure.** AirPods in the closed case, trigger the switch. Program reports failure instead of hanging or pretending success.
5. **Repeatability.** Run checks 1-3 three times in a row. All three cycles pass without rebooting or re-pairing.

## Non-goals

- Battery level display (earbuds or case)
- Ear detection / auto-pause
- Noise control mode switching
- Tray UI, installer, auto-start, settings
- Anything from the original PRD's milestones 2-10
- Making the iPhone take the AirPods back without any iPhone-side involvement (see Unknowns)

## Constraints and known unknowns

**Constraints**

- Windows 11 laptop, AirPods Pro 3, iPhone. AirPods already paired to both.
- Language for the real project is decided *after* the spike (see spike notes).
- The whole thing starts as a CLI script. Hotkey binding comes later and is just "run this command on keypress."

**Known unknowns (what the spike must answer)**

1. **Can Windows pull the AirPods while the iPhone holds the connection?** The reconnect call is a request, not a command. If the iPhone is actively playing, the AirPods may ignore it. If so, does pausing the iPhone first make the pull reliable?
2. **Is there any way to push audio back to the iPhone from Windows?** Almost certainly not: Windows can only disconnect, and the iPhone reclaims on its own next playback (or via an iOS Shortcut with "Change Playback Destination"). If a true one-key round trip is required, an iOS Shortcut is part of the solution, and that's a scope decision to make explicitly.
3. **Which reconnect mechanism works on this hardware:** the `KSPROPERTY_ONESHOT_RECONNECT` call into the Bluetooth audio driver (what Windows' own "Connect" button sends, used by open-source tools like AirPodsDesktop and easy-handoff), or the older `BluetoothSetServiceState` fallback (enables/disables the A2DP service, which installs/removes the driver - heavier and slower)?
4. **AirPods Pro 3 specifics:** nothing in the open-source projects documents this model yet. The reconnect mechanism is standard A2DP behavior, so it should carry over, but "should" is doing a lot of work there. The spike settles it.

## Spike plan (one evening, 2-3 hours, throwaway)

A spike answers one question: **can my own code make the AirPods connect to this laptop?** Single file, no architecture, no tests, delete it after.

1. **Setup (10 min).** AirPods paired to the laptop, currently connected to the iPhone. Write down success: "AirPods audio plays from the laptop within 5 seconds of running the program."
2. **List devices (30 min).** Console program that prints paired Bluetooth devices with name and address. Confirms the AirPods show up and that I can identify them by address, not name.
3. **Read the reference (30-45 min).** Read how AirPodsDesktop (C++, `SpriteOvO/AirPodsDesktop`) or easy-handoff (Rust, `tattsun/easy-handoff`) sends `KSPROPERTY_ONESHOT_RECONNECT` via the `KSPROPSETID_BtAudio` property set. Before running anything, write 3-4 sentences in my own words describing what the call does.
4. **Reproduce the call (1 hr).** Smallest possible program that sends the reconnect property to the AirPods' audio endpoint. Run it. Observe.
5. **Verify (15 min).** Play audio on the laptop. Did the AirPods connect? Did audio actually route? Time it. Note errors.
6. **Failure cases (20 min).** AirPods in the case; AirPods out of range; iPhone actively playing during the pull. Note what happens in each.
7. **Spike notes (15 min).** Write `spike-notes.md`: what worked, what didn't, what I now know, what's still unknown, and my language choice for the real project with one sentence on why.

**Exit criteria:** I can explain every line of the spike without looking at a chat, and I know whether the reconnect call works on my hardware.

**Agent rules during the spike:** the agent may write the program and explains the APIs and the program as well. I should be able to explain every line before treating the spike as complete.

## Language decision (after the spike)

- **C++:** matches the reference code directly, no translation layer between me and the Win32 API. Steeper tooling.
- **C#:** calls the same Win32 functions via P/Invoke, easier Windows tooling, but I'd be translating C++ examples while still learning the API.
- **Decision rule:** use whichever language the working spike is in for the CLI prototype; reconsider only for a later UI. Prefer the one I can explain better in an interview.

## Sources

- `BluetoothSetServiceState` (Win32 fallback, installs/removes the A2DP driver): https://learn.microsoft.com/en-us/windows/win32/api/bluetoothapis/nf-bluetoothapis-bluetoothsetservicestate
- easy-handoff (Rust tray app doing exactly this; documents that `KSPROPERTY_ONESHOT_RECONNECT`/`DISCONNECT` on `KSPROPSETID_BtAudio` is what Windows' own Connect button sends): https://github.com/tattsun/easy-handoff
- AirPodsDesktop (C++ reference implementation): https://github.com/SpriteOvO/AirPodsDesktop

