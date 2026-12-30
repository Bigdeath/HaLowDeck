# Security & publication hygiene

HaLowDeck is designed for the owner's local network. The current HTTP and MQTT transports are not encrypted; use a trusted network, a dedicated MQTT broker identity with minimal topic ACLs, never expose the service to the public internet. The web password is not hardcoded; the provisioning tool accepts it locally and stores only a salted derived hash. The default configuration does not enable external streams.

The GitHub repository must contain only the independent project source, synthetic tests and inspected/redacted photos. Do not publish:
- any original camera/monitor images, OEM libraries, personal configs, app partition binaries, private recovery dumps or captured telemetry/pictures;
- any public **installation-specific** OTA key, private signing key, serial, hardware identifier, real LAN/external IP, Tuya IDs, cloud tokens, Wi-Fi credentials or full dump hashes;
- physical labels, QR codes, identifiable homes or people in documentation images.

A reference SHA256 of the known **OEM application partition** is used solely as a hardware/firmware compatibility gate; it is not the personal full backup hash. The private 192.168.133.0/24 HaLow segment is a tested board protocol constant, not the owner's home-network address. Fixtures use invented private addresses and deliberately fake passwords.

The source-only export has no repository history and no owner files. The locally built app image is never a release artifact because it contains owner-supplied OEM software. Choose a license for the original project code and review the vendor SDK/attribution constraints before publication. Do not imply that vendor firmware is relicensed.

If you discover a privacy or authentication problem, contact the maintainer privately rather than posting live credentials or raw dumps in an issue.
