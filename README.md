# Tricord-3rd
Changelog

This is an unofficial build of TriCord (a Discord client for the Nintendo 3DS by 2b-zipper). It is made of the official v0.6.1 source plus the patch in this repository, and is released under the same license (GPL-3.0). Version numbers here (0.7.x) are this build's own and do not match the official releases.

Based on: official TriCord v0.6.1
Tested on: New 3DS <!-- add the models and system versions you tried -->
Not affiliated with, or supported by, the official TriCord project. Please do not report problems with this build to the official repository.
0.7.5
Added

Sending images and videos

Press R in a channel to pick a file from the SD card and send it.
Images: png, jpg, jpeg, gif, webp. Videos: mp4, m4v, mov, webm.
Files are streamed from the SD card while uploading, so a large video does not need to fit in memory.
An upload has no total time limit. It is only given up when it stalls (under 1 KB/s for a minute).
A message that Discord rejects as too large shows its own message.

File picker

Always starts at the top of the SD card (sdmc:/).
B goes up one folder (and closes the picker at the top), X cancels, A selects.
Images have a small preview next to their name, and the selected image is shown larger on the bottom screen.
Previews are made on a background thread. For photos too big to decode safely, the JPEG's built-in EXIF thumbnail is used instead.

Uploads keep going when you leave the channel

Leaving a channel while a file is uploading no longer makes it look as if the file was never sent.
The "Uploading..." message comes back when you return to the channel.
A message tells you when an upload finished or failed, wherever you are in the app.

Forwarding messages

X menu → Forward, then choose the destination in the usual server / channel / DM list (B on the server list cancels).
Sent the same way as Discord's own Forward.

Voice messages

X menu → Play voice message (and Stop) on a message that carries a voice message.
The audio is decoded half a second at a time on a background thread, so memory use stays small however long the message is, and it does not stall other network requests. This was designed with the Old 3DS in mind.

Full-screen image viewer

Press L on a message with an image (or X menu → View full screen) to show it on the whole top screen.
◀ ▶ switch between the images of the message, B closes. Your place in the channel is kept.

Saving attachments

X menu → Save to SD card saves every attachment of the message (images, videos and other files). In the viewer, A saves the current image.
Files are written to sdmc:/TriCord/saved/. A name that already exists gets  (1),  (2), and so on.
Downloads go straight to the SD card, so large videos do not use memory.
Changed
The bottom-screen key hints now include R: Image/Video, and L: Zoom when the selected message has an image. They wrap onto a second line when too long, so they never run under the buttons.
The call button is now above the reaction button instead of to its left.
New texts are available in English and Japanese. Other languages show the English text for them.
Fixed
A toast message shown from a network thread could, rarely, crash the app. It is now safe to show from any thread.
Known limitations
Images shown full screen are the same size as in the chat (up to 512 px on New 3DS, 256 px on Old 3DS), so they are not sharper than that.
No progress display for uploads and saves yet.
Videos have no preview image. WebP images have no preview in the file picker.
Forwarding to forum and voice channels is not possible.
On the Old 3DS, uploads, downloads and image loading are slower than on the New 3DS because of its slower processor.
Under the hood

For people reading the code:

HttpRequest can now send a file as multipart/form-data (filePath) and write a response straight to a file (outputPath). NetworkManager has enqueueUpload() and enqueueDownload().
DiscordClient::sendFile() and DiscordClient::forwardMessage() (a message reference of type 1).
New files: ui/file_picker_screen, ui/forward_request, ui/upload_tracker, utils/voice_message_player, utils/ogg_opus, utils/exif_thumbnail.
A small incremental Ogg Opus reader is used for voice messages. It was checked against real files, and against damaged files under AddressSanitizer.
Building

This build is produced from the official source and a patch (tricord-0.7.5.patch) by a GitHub Actions workflow (.github/workflows/build.yml). It builds TriCord.cia and TriCord.3dsx and publishes them under Releases.
