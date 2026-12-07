# TriCord-3rd-Enhanced feature patch

This repository's current baseline is the v0.7.8 source tree. The first incremental feature patch is `patches/tricord-0.7.8-reply-jump.patch`; it adds a message-menu action to jump to a reply's source, fetching the source message by ID if it is outside the loaded history.

Apply from the repository root with:

```sh
patch -p1 < patches/tricord-0.7.8-reply-jump.patch
```

This is an incremental patch, not the complete requested feature set. QR display/scan, pin-list navigation, launcher mention/reply lists, and video playback remain to be implemented. Full video playback on 3DS requires codec and memory constraints to be assessed separately; the current source supports video uploads and attachment downloads, not in-app playback.
