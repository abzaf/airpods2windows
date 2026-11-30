# Experimental AAP KMDF client

Companion to the self-contained `../applePodsPro.cpp`. This is a modified
Microsoft `bluetooth/bthecho` client and common library, pinned to commit
`d49bb7d72f3651952b2b6e4ad28d14fe2247eb69` in
[Windows-driver-samples](https://github.com/microsoft/Windows-driver-samples/tree/d49bb7d72f3651952b2b6e4ad28d14fe2247eb69/bluetooth/bthecho).
The upstream MS-PL license is retained in [LICENSE](LICENSE). Original function
names and common reader helpers remain to make comparison with upstream easier;
the echo server and echo app are not included.

**Status (2026-11-24, latest recheck):** Visual Studio driver integration and
matching SDK/WDK `10.0.28000.0` are installed. Both Debug/x64 projects compiled
successfully. On a Windows filesystem copy, package signability checks and catalog
generation passed with no Inf2Cat errors/warnings; MSBuild test-signed the driver
and catalog. No installation, Driver Verifier run, or AirPods AAP connection has
been performed.
This is an exploratory kernel driver, not a validated driver package.

## Build and bind

Install a compatible Visual Studio, Windows SDK, and **Windows Driver Kit** with
the `WindowsKernelModeDriver10.0` toolset and KMDF/WPP build support. The Desktop
C++ workload alone cannot build this driver. Use a checkout/copy on a Windows
filesystem (for example `C:\src\airpods2windows`): Inf2Cat's lowercased file lookups
failed on this checkout's case-sensitive WSL UNC share even though compilation
succeeded. From a Developer Command Prompt at that repository root, selecting the
SDK/WDK pair confirmed on this machine:

```bat
msbuild aap-driver\common\lib\bthecho.vcxproj /t:Build /p:Configuration=Debug /p:Platform=x64 /p:WindowsTargetPlatformVersion=10.0.28000.0 /p:WDKBuildFolder=10.0.28000.0
msbuild aap-driver\bthcli\sys\BthEchoSampleCli.vcxproj /t:Build /p:Configuration=Debug /p:Platform=x64 /p:WindowsTargetPlatformVersion=10.0.28000.0 /p:WDKBuildFolder=10.0.28000.0
```

Build the common library first; the client project links its matching
`common\lib\x64\Debug\bthecho.lib`. The driver target is `AirPodsAap.sys`;
`AirPodsAap.inx` generates `AirPodsAap.inf` and names `AirPodsAap.cat`.
The successful validation build's package and public test certificate were copied
to `bthcli/sys/x64/Debug/windows-package/` in this workspace (ignored build
artifacts). The `.cer` has not been installed as trusted. MSBuild's automatic
test signature does not establish trust or make the driver loadable under the
machine's current signing policy. Use the WDK's test-driver signing workflow
on a Windows test machine before binding the driver. This repository does not install certificates or
change Secure Boot/signing policy. A source build alone does not make the package
loadable. See Microsoft's
[driver package signing guidance](https://learn.microsoft.com/en-us/windows-hardware/drivers/install/driver-signing)
and [bthecho setup](https://github.com/microsoft/Windows-driver-samples/blob/d49bb7d72f3651952b2b6e4ad28d14fe2247eb69/bluetooth/bthecho/README.md).

Pair the AirPods in Windows Settings, then run `applePodsPro.exe --list-devices`
to record their classic address and Windows ID. In Device Manager, inspect the
**AAP Server** service's Hardware IDs and parent device. Confirm that its parent
is the selected AirPods, with a service ID beginning:

```text
BTHENUM\{74ec2172-0bad-4d01-8f77-997b2be0722a}
```

Use **Update driver → Browse → Let me pick → Have Disk** for that service instance
and the signed `AirPodsAap.inf`. Bind this service only; preserve the Bluetooth
radio, audio, and BLE drivers. The service UUID comes from published AAP SDP
observations (see root README); its presence and PSM on this Pro 3 still require
hardware confirmation. If the service ID differs, inspect the real SDP record
before changing the INF or service UUID. Remove this experimental binding with
**Roll Back Driver** or uninstall its service driver in Device Manager when done.

## Interface and lifecycle

The interface GUID is `46935d44-55bb-4da5-a8ac-317b65229011`. The driver allows
one open handle per service instance. User mode locates the interface by its
`BTHENUM\DEV_<classic address>` ancestor before opening it, then checks the
returned numeric address again. No advertising address or display name is used.

| App operation | Driver operation |
| --- | --- |
| `CreateFileW`, overlapped | Query AAP's SDP record, require L2CAP PSM `0x1001`, submit `BRB_L2CA_OPEN_CHANNEL`, save channel and negotiated MTUs. |
| `IOCTL_AAP_GET_INFO` | Return ABI version, classic address, SDP PSM, MTUs, and connection state. |
| `ReadFile`, overlapped | Submit inbound `BRB_L2CA_ACL_TRANSFER` with `ACL_SHORT_TRANSFER_OK`; require an inbound-MTU-sized buffer; return the completed BRB's `BufferSize`. |
| `WriteFile`, overlapped | Submit a separate outbound ACL transfer, bounded by outbound MTU. The parallel queue allows writes with a read pending. |
| `CancelIoEx` and drain | Cancel user I/O and observe completion before freeing its buffer or `OVERLAPPED`. |
| `CloseHandle` / file cleanup | Close L2CAP with `BRB_L2CA_CLOSE_CHANNEL`; clear the saved handle. Cleanup also closes on process exit. |

`OPEN_CHANNEL` requires `CF_LINK_AUTHENTICATED | CF_LINK_ENCRYPTED` and sets
`IncomingQueueDepth = 10`. The sample's legacy/basic channel path is used rather
than its enhanced-channel path. SDP synchronous requests have ten-second I/O
timeouts. Channel-open duration is managed by the Bluetooth stack; cancellation
of `CreateFile` can be delayed while the driver's SDP phase completes.

Read/write completion and remote-disconnect callbacks retain the sample's
request/connection lifetime model. The app reposts each completed read, sends
the handshake and subscription in separate writes while the first read is
outstanding, and retries with a new handle after failure. Shutdown cancels and
drains before closing. If lower-stack cancellation stalls, the app must wait
for completion to keep the I/O buffers valid; the scan duration is not a hard
process-exit deadline.

`common/inc/public.h` defines ABI v1. Its 24-byte `AAP_INFO` and IOCTL/GUID are
mirrored in `applePodsPro.cpp` to preserve the CLI's single-file build. Change both
together. The channel handle stays in kernel mode.

## Required hardware verification

After building, signing, and installing, follow the root README's two-session
stem-switch test. Record firmware, address, service ID/PSM, negotiated MTUs,
errors, received frames, and reconnect results in `../changelog.md`. Also test
process exit with a read pending, remote power-off, surprise removal, out of
range, failed SDP, and reconnect. Run Driver Verifier on the test machine.
Until those checks pass, successful kernel cleanup and live mode reporting
remain unverified.
