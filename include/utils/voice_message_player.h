#ifndef VOICE_MESSAGE_PLAYER_H
#define VOICE_MESSAGE_PLAYER_H

#include <3ds.h>
#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

namespace Utils {

// Plays Discord voice messages: Ogg files holding Opus audio. The whole message is downloaded and
// decoded to 16 kHz mono before playback starts, which keeps the code simple for short clips.
class VoiceMessagePlayer {
  public:
	static constexpr int SAMPLE_RATE = 16000;
	// Longer messages are cut off here, so the decoded audio stays within a few MB of linear memory.
	static constexpr int MAX_SECONDS = 120;
	static constexpr size_t MAX_DOWNLOAD_BYTES = 4 * 1024 * 1024;

	static VoiceMessagePlayer &getInstance();

	// Starts downloading and playing the message at `url`. Replaces any message that is playing.
	void play(const std::string &url);
	void stop();
	// True while a message is downloading or playing.
	bool isActive();
	// Call once per frame from the main thread: frees finished audio.
	void update();
	// Returns and clears the i18n key of the last failure, or "" if there was none.
	std::string takeError();

  private:
	VoiceMessagePlayer() = default;
	VoiceMessagePlayer(const VoiceMessagePlayer &) = delete;
	VoiceMessagePlayer &operator=(const VoiceMessagePlayer &) = delete;

	void startPlayback(const std::vector<int16_t> &pcm);
	void releaseBuffer();

	std::mutex mutex;
	bool downloading = false;
	// Bumped by every play() and stop(), so a download that finishes late can tell it was replaced.
	unsigned generation = 0;
	int16_t *samples = nullptr;
	ndspWaveBuf waveBuf = {};
	bool channelReady = false;
	std::string errorKey;
};

} // namespace Utils

#endif // VOICE_MESSAGE_PLAYER_H
