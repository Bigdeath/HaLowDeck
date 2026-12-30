# Architektur / Architecture

    Local RTSP server(s) -> wlan0 -> HaLowDeck extension in camera
                                -> three virtual HaLow identities on hg0
                                -> original F133 handheld monitor, slots 2–4

    OEM camera pipeline -------------------------------------------------> slot 1

HaLowDeck maintains a strict boundary between the original camera and additional sources. The camera has a conventional home-network WLAN and a private HaLow radio interface; the monitor only uses the HaLow side. Adding the three logical identities does not substitute the original camera's physical MAC or address. Each installation generates its own locally administered virtual MACs. Only the tested hardware profile's private HaLow subnet and monitor address remain protocol constants; they are not the owner's home WLAN settings.

The additional streams use RTSP-over-TCP, bounded H.264 RTP depacketization, SPS/PPS and keyframe gating, and the OEM's LDT transport interface from the **owner's own** firmware. No OEM implementation is included in this repository. Virtual slots reconnect independently; full and split stream URLs can differ. The tested board has limited available RAM; no video transcoding on the camera is performed.

Components:

- Configuration: validated RTSP private IPv4 endpoints, bounded URL paths, per-slot settings; atomic write.
- Web: local authenticated HTTP, a password hash (PBKDF2-HMAC-SHA256 with salt), RAM session and strict Origin/Host handling.
- MQTT: local MQTT 3.1.1 config transport, dedicated account/ACL, HA Discovery for supported config commands. No arbitrary shell operations. TLS and native feature mappings are not yet implemented.
- Stream runtime: original OEM libraries dynamically loaded on the target board, RTP/H.264 gate and LDT video transport.
- OTA: immutable first-stage boot/helper files, owner public-key trust, Ed25519 package signatures and monotonic version floor, explicit trial + commit + rollback. Staged into a private tmpfs; no executable launched directly from the SD filesystem.
- Recovery: independent isolated UART boot with unmodified OEM kernel/rootfs; user-provided original backup and local flash utility.

## Limitations

This is not a universal camera operating system. Original camera control and cloud logic remain OEM behavior. Foreign stream audio and monitor selection are not fully hardware validated. Native local DP mapping, Tuya-disable and true signal bars are future work. Do not claim a native outcome just because a UI input exists.
