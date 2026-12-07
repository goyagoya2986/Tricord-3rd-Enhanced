#include "utils/voice_message_player.h"
#include "log.h"
#include "network/network_manager.h"
#include "utils/ogg_opus.h"
#include <algorithm>
#include <cstring>

namespace Utils {

namespace {

// libctru channels 0 and 1 belong to voice calls and the sound effects.
constexpr int NDSP_CHANNEL = 2;
} // namespace

VoiceMessagePlayer &VoiceMessagePlayer::getInstance() {
	static VoiceMessagePlayer instance;
	return instance;
}

void VoiceMessagePlayer::play(const std::string &url) {
	unsigned myGeneration;
	{
		std::lock_guard<std::mutex> lock(mutex);
		if (channelReady) {
			ndspChnWaveBufClear(NDSP_CHANNEL);
		}
		releaseBuffer();
		errorKey.clear();
		downloading = true;
		myGeneration = ++generation;
	}

	Network::NetworkManager::getInstance().enqueue(
	    url, "GET", "", Network::RequestPriority::INTERACTIVE, [this, myGeneration](Network::HttpResponse &resp) {
		    std::vector<int16_t> pcm;
		    bool decoded = false;
		    const bool downloaded = resp.success && resp.statusCode < 400 && resp.body.size() <= MAX_DOWNLOAD_BYTES;
		    if (downloaded) {
			    decoded = OggOpus::decode(resp.body, SAMPLE_RATE, MAX_SECONDS, pcm);
		    }

		    std::lock_guard<std::mutex> lock(mutex);
		    if (myGeneration != generation) {
			    return; // stopped or replaced while downloading
		    }
		    downloading = false;
		    if (!decoded) {
			    Logger::log("Voice message failed: status %ld, %zu bytes", resp.statusCode, resp.body.size());
			    errorKey = downloaded ? "message.voice_unsupported" : "message.voice_failed";
			    return;
		    }
		    startPlayback(pcm);
	    });
}

void VoiceMessagePlayer::startPlayback(const std::vector<int16_t> &pcm) {
	// ndsp reads audio from linear memory.
	samples = static_cast<int16_t *>(linearAlloc(pcm.size() * sizeof(int16_t)));
	if (!samples) {
		errorKey = "message.voice_failed";
		return;
	}
	memcpy(samples, pcm.data(), pcm.size() * sizeof(int16_t));
	DSP_FlushDataCache(samples, pcm.size() * sizeof(int16_t));

	ndspChnReset(NDSP_CHANNEL);
	ndspChnSetInterp(NDSP_CHANNEL, NDSP_INTERP_LINEAR);
	ndspChnSetRate(NDSP_CHANNEL, (float)SAMPLE_RATE);
	ndspChnSetFormat(NDSP_CHANNEL, NDSP_FORMAT_MONO_PCM16);
	float mix[12];
	memset(mix, 0, sizeof(mix));
	mix[0] = 1.0f;
	mix[1] = 1.0f;
	ndspChnSetMix(NDSP_CHANNEL, mix);
	channelReady = true;

	memset(&waveBuf, 0, sizeof(waveBuf));
	waveBuf.data_vaddr = samples;
	waveBuf.nsamples = (u32)pcm.size();
	ndspChnWaveBufAdd(NDSP_CHANNEL, &waveBuf);
}

void VoiceMessagePlayer::releaseBuffer() {
	if (samples) {
		linearFree(samples);
		samples = nullptr;
	}
}

void VoiceMessagePlayer::stop() {
	std::lock_guard<std::mutex> lock(mutex);
	generation++;
	downloading = false;
	if (channelReady) {
		ndspChnWaveBufClear(NDSP_CHANNEL);
	}
	releaseBuffer();
}

bool VoiceMessagePlayer::isActive() {
	std::lock_guard<std::mutex> lock(mutex);
	if (downloading) {
		return true;
	}
	return samples && (waveBuf.status == NDSP_WBUF_QUEUED || waveBuf.status == NDSP_WBUF_PLAYING);
}

void VoiceMessagePlayer::update() {
	std::lock_guard<std::mutex> lock(mutex);
	if (samples && waveBuf.status == NDSP_WBUF_DONE) {
		releaseBuffer();
	}
}

std::string VoiceMessagePlayer::takeError() {
	std::lock_guard<std::mutex> lock(mutex);
	std::string key = std::move(errorKey);
	errorKey.clear();
	return key;
}

} // namespace Utils
