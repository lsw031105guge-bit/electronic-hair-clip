# AURA Cover iPhone companion

The app connects to `AURA Earring` over Nordic UART Service. Firmware sends:

```text
META<TAB>title<TAB>artist<TAB>album<LF>
```

The app searches NetEase Cloud Music first, falls back to Apple's public
iTunes Search API, crops the result to 64×64 RGB565, and sends it back as:

```text
ARTBEGIN<TAB>4096<LF>
ART<TAB>pixel-offset<TAB>RGB565-hex...<LF>
ARTEND<LF>
```

## Build

1. Install the full Xcode app from the Mac App Store and open it once.
2. Install XcodeGen: `brew install xcodegen`.
3. From this directory run `xcodegen generate`.
4. Open `AuraCover.xcodeproj`, select your Apple ID team under Signing, connect
   the iPhone, and Run. A free Apple ID is sufficient for local testing; no
   Apple Music subscription is required.
5. Keep Bluetooth permission enabled. Start the app once in the foreground and
   tap **Connect AURA Earring**. The `bluetooth-central` background mode lets
   Core Bluetooth deliver later characteristic updates while iOS permits it.

NetEase endpoints used here are anonymous endpoints on `music.163.com`, not a
stable public hardware API. The Apple lookup and animated bird are fallbacks.
