#ifndef VOICE_MESSAGE_PLAYER_H
#define VOICE_MESSAGE_PLAYER_H

#include "utils/worker_thread.h"
#include <3ds.h>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>

namespace Utils {

// Plays Discord voice messages: Ogg files holding Opus audio. The file is downloaded, then a background
// thread decodes it half a second at a time into a small ring of buffers that the DSP plays in turn.
// Memory use therefore stays tiny however long the message is, which matters on the Old 3DS.
class VoiceMessagePlayer {
  public:
	static constexpr int SAMPLE_RATE = 16000;
	static constexpr int CHUNK_SAMPLES = SAMPLE_RATE / 2;
	static constexpr int RING_SIZE = 6;
	// Messages Discord allows are far shorter than this; it only guards against a runaway file.
	static constexpr int MAX_SECONDS = 20 * 60;

	static VoiceMessagePlayer &getInstance();

	// Starts downloading and playing the message at `url`. Replaces any message that is playing.
	void play(const std::string &url);
	void stop();
	// True while a message is downloading, decoding or still audible.
	bool isActive();
	// Returns and clears the i18n key of the last failure, or "" if there was none.
	std::string takeError();

  private:
	VoiceMessagePlayer() = default;
	~VoiceMessagePlayer();
	VoiceMessagePlayer(const VoiceMessagePlayer &) = delete;
	VoiceMessagePlayer &operator=(const VoiceMessagePlayer &) = delete;

	void decodeLoop(std::shared_ptr<std::string> data, unsigned myGeneration);
	bool prepareRing();
	void setError(const char *key);

	std::mutex mutex;
	bool downloading = false;
	bool decoding = false;
	// Bumped by every play() and stop(), so a thread or download from before can tell it was replaced.
	unsigned generation = 0;

	int16_t *ring = nullptr;
	ndspWaveBuf waveBufs[RING_SIZE] = {};
	bool channelReady = false;
	WorkerThread decodeThread;
	std::string errorKey;
};

} // namespace Utils

#endif // VOICE_MESSAGE_PLAYER_H
