# PeerJS compatibility test (development only)

This directory tests an experimental C++ peer against the actual Web version's
`WebRTCManager`, PeerJS 1.5.2, and a loopback-only PeerServer. The test sends a
page change and a 64 KiB file in both directions, including PeerJS BinaryPack
fragmentation. The test exercises `PeerSync`, which is not yet enabled in the
desktop application or included in its installers.

The GitHub Actions workflow builds libdatachannel at the pinned commit in the
workflow, builds `peer_trial`, installs the locked npm test dependencies, and
runs Chromium against the local server. A browser policy that disables
non-proxied UDP can prevent local WebRTC candidates even when signaling works.
