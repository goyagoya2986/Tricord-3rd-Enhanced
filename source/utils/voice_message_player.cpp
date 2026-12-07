#include "utils/voice_message_player.h"
#include "log.h"
#include "network/network_manager.h"
#include "utils/ogg_opus.h"
#include "utils/system_utils.h"
#include <cstring>

namespace Utils {

namespace {

// libctru channels 0 and 1 belong to voice calls and the sound effects.
constexpr int NDSP_CHANNEL = 2;
// A voice message is about 3 KB per second, so these limits are generous.
constexpr size_t MAX_DOWNLOAD_BYTES_NEW = 4 * 1024 * 1024;
constexpr size_t MAX_DOWNLOAD_BYTES_OLD = 2 * 1024 * 1024;
constexpr size_t DECODE_STACK = 64 * 1024;
constexpr s64 WAIT_NANOSECONDS = 30LL * 1000 * 1000;

bool isBusy(const ndspWaveBuf &buf) { return buf.status == NDSP_WBUF_QUEUED || buf.status == NDSP_WBUF_PLAYING; }

} // namespace

VoiceMessagePlayer &VoiceMessagePlayer::getInstance() {
	static VoiceMessagePlayer instance;
	return instance;
}

VoiceMessagePlayer::~VoiceMessagePlayer() {
	// At exit, tell the decode thread to give up, since the DSP will never free its buffers.
	{
		std::lock_guard<std::mutex> lock(mutex);
		generation++;
	}
	decodeThread.join();
}

void VoiceMessagePlayer::setError(const char *key) {
	std::lock_guard<std::mutex> lock(mutex);
	errorKey = key;
}

// The ring is one linear-memory block, split into RING_SIZE chunks. It is made once and kept.
bool VoiceMessagePlayer::prepareRing() {
	if (!ring) {
		ring = static_cast<int16_t *>(linearAlloc((size_t)RING_SIZE * CHUNK_SAMPLES * sizeof(int16_t)));
	}
	return ring != nullptr;
}

void VoiceMessagePlayer::play(const std::string &url) {
	unsigned myGeneration;
	{
		std::lock_guard<std::mutex> lock(mutex);
		if (channelReady) {
			ndspChnWaveBufClear(NDSP_CHANNEL);
		}
		errorKey.clear();
		downloading = true;
		myGeneration = ++generation;
	}

	const size_t maxBytes = System::isNew3DS() ? MAX_DOWNLOAD_BYTES_NEW : MAX_DOWNLOAD_BYTES_OLD;

	Network::NetworkManager::getInstance().enqueue(
	    url, "GET", "", Network::RequestPriority::INTERACTIVE,
	    [this, myGeneration, maxBytes](Network::HttpResponse &resp) {
		    const bool downloaded = resp.success && resp.statusCode < 400 && resp.body.size() <= maxBytes;

		    {
			    std::lock_guard<std::mutex> lock(mutex);
			    if (myGeneration != generation) {
				    return; // stopped or replaced while downloading
			    }
			    downloading = false;
			    if (!downloaded) {
				    Logger::log("Voice message failed: status %ld, %zu bytes", resp.statusCode, resp.body.size());
				    errorKey = "message.voice_failed";
				    return;
			    }
			    decoding = true;
		    }

		    // Decoding is slow on the Old 3DS, so it runs on its own thread and not on the network thread,
		    // which would stall every other request while it worked.
		    auto data = std::make_shared<std::string>(std::move(resp.body));
		    decodeThread.start([this, data, myGeneration] { decodeLoop(data, myGeneration); }, 3, DECODE_STACK, true);
	    });
}

void VoiceMessagePlayer::decodeLoop(std::shared_ptr<std::string> data, unsigned myGeneration) {
	OggOpusReader reader;
	const bool usable = reader.open(*data, SAMPLE_RATE) && prepareRing();

	{
		std::lock_guard<std::mutex> lock(mutex);
		if (myGeneration != generation) {
			return;
		}
		if (!usable) {
			Logger::log("Voice message is not a supported Ogg Opus file");
			errorKey = "message.voice_unsupported";
			decoding = false;
			return;
		}

		// Start from a clean channel, since an earlier message may have left things queued.
		ndspChnReset(NDSP_CHANNEL);
		ndspChnSetInterp(NDSP_CHANNEL, NDSP_INTERP_LINEAR);
		ndspChnSetRate(NDSP_CHANNEL, (float)SAMPLE_RATE);
		ndspChnSetFormat(NDSP_CHANNEL, NDSP_FORMAT_MONO_PCM16);
		float mix[12];
		memset(mix, 0, sizeof(mix));
		mix[0] = 1.0f;
		mix[1] = 1.0f;
		ndspChnSetMix(NDSP_CHANNEL, mix);
		memset(waveBufs, 0, sizeof(waveBufs));
		channelReady = true;
	}

	size_t totalSamples = 0;
	const size_t maxSamples = (size_t)SAMPLE_RATE * MAX_SECONDS;
	int slot = 0;

	while (totalSamples < maxSamples) {
		// Wait for the DSP to finish with this chunk's buffer before decoding over it.
		for (;;) {
			{
				std::lock_guard<std::mutex> lock(mutex);
				if (myGeneration != generation) {
					return;
				}
				if (!isBusy(waveBufs[slot])) {
					break;
				}
			}
			svcSleepThread(WAIT_NANOSECONDS);
		}

		int16_t *chunk = ring + (size_t)slot * CHUNK_SAMPLES;
		const size_t count = reader.read(chunk, CHUNK_SAMPLES);
		if (count == 0) {
			break;
		}

		std::lock_guard<std::mutex> lock(mutex);
		if (myGeneration != generation) {
			return;
		}
		DSP_FlushDataCache(chunk, count * sizeof(int16_t));
		ndspWaveBuf &buf = waveBufs[slot];
		memset(&buf, 0, sizeof(buf));
		buf.data_vaddr = chunk;
		buf.nsamples = (u32)count;
		ndspChnWaveBufAdd(NDSP_CHANNEL, &buf);

		totalSamples += count;
		slot = (slot + 1) % RING_SIZE;
	}

	std::lock_guard<std::mutex> lock(mutex);
	if (myGeneration == generation) {
		decoding = false;
	}
}

void VoiceMessagePlayer::stop() {
	std::lock_guard<std::mutex> lock(mutex);
	generation++;
	downloading = false;
	decoding = false;
	if (channelReady) {
		ndspChnWaveBufClear(NDSP_CHANNEL);
	}
}

bool VoiceMessagePlayer::isActive() {
	std::lock_guard<std::mutex> lock(mutex);
	if (downloading || decoding) {
		return true;
	}
	if (!channelReady) {
		return false;
	}
	for (const ndspWaveBuf &buf : waveBufs) {
		if (isBusy(buf)) {
			return true;
		}
	}
	return false;
}

std::string VoiceMessagePlayer::takeError() {
	std::lock_guard<std::mutex> lock(mutex);
	std::string key = std::move(errorKey);
	errorKey.clear();
	return key;
}

} // namespace Utils
