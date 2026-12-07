# PeerJS compatibility test (development only)

This directory tests an experimental C++ peer against the actual Web version's
`WebRTCManager`, PeerJS 1.5.2, and a loopback-only PeerServer. The test sends a
page change and a 64 KiB file in both directions, including PeerJS BinaryPack
fragmentation. The test exercises the same `PeerSync` implementation used by
desktop builds configured with `SUPERSHEETS_ENABLE_PEER_SYNC=ON`.

The GitHub Actions workflow builds libdatachannel at the pinned commit in the
workflow, builds `peer_trial`, installs the locked npm test dependencies, and
runs Chromium against the local server. A browser policy that disables
non-proxied UDP can prevent local WebRTC candidates even when signaling works.
