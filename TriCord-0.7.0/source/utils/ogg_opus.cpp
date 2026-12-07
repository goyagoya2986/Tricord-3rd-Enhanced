#include "utils/ogg_opus.h"
#include <cstring>
#include <opus.h>

namespace Utils {
namespace OggOpus {

bool decode(const std::string &data, int sampleRate, int maxSeconds, std::vector<int16_t> &pcm) {
	const uint8_t *bytes = reinterpret_cast<const uint8_t *>(data.data());
	const size_t size = data.size();
	// The longest frame Opus can produce is 120 ms.
	const int maxFrameSamples = sampleRate * 120 / 1000;
	const size_t maxSamples = (size_t)sampleRate * maxSeconds;

	OpusDecoder *decoder = nullptr;
	int channels = 0;
	int skip = 0;
	int packetIndex = 0;
	bool ok = true;

	std::vector<uint8_t> packet;
	std::vector<int16_t> frame;
	pcm.clear();

	auto handlePacket = [&]() {
		packetIndex++;
		if (packetIndex == 1) {
			// "OpusHead": version, channel count, pre-skip, input rate, gain, channel mapping family.
			if (packet.size() < 19 || memcmp(packet.data(), "OpusHead", 8) != 0) {
				ok = false;
				return;
			}
			channels = packet[9];
			const int preSkip48k = packet[10] | (packet[11] << 8);
			// Only plain mono or stereo is supported, which is what Discord produces.
			if ((channels != 1 && channels != 2) || packet[18] != 0) {
				ok = false;
				return;
			}
			skip = preSkip48k * sampleRate / 48000;
			int err = 0;
			decoder = opus_decoder_create(sampleRate, channels, &err);
			if (!decoder || err != OPUS_OK) {
				decoder = nullptr;
				ok = false;
				return;
			}
			frame.assign((size_t)maxFrameSamples * channels, 0);
			return;
		}
		if (packetIndex == 2) {
			return; // "OpusTags"
		}
		if (!decoder || pcm.size() >= maxSamples) {
			return;
		}

		const int decoded =
		    opus_decode(decoder, packet.data(), (opus_int32)packet.size(), frame.data(), maxFrameSamples, 0);
		if (decoded < 0) {
			return; // skip a damaged packet and keep going
		}
		for (int i = 0; i < decoded; i++) {
			int value = frame[(size_t)i * channels];
			if (channels == 2) {
				value = (value + frame[(size_t)i * 2 + 1]) / 2;
			}
			if (skip > 0) {
				skip--;
				continue;
			}
			pcm.push_back((int16_t)value);
		}
	};

	size_t pos = 0;
	while (ok && pos + 27 <= size) {
		if (memcmp(bytes + pos, "OggS", 4) != 0) {
			ok = false;
			break;
		}
		const uint8_t headerType = bytes[pos + 5];
		const size_t segmentCount = bytes[pos + 26];
		if (pos + 27 + segmentCount > size) {
			break;
		}
		const uint8_t *segments = bytes + pos + 27;
		size_t dataPos = pos + 27 + segmentCount;
		size_t pageBytes = 0;
		for (size_t i = 0; i < segmentCount; i++) {
			pageBytes += segments[i];
		}
		if (dataPos + pageBytes > size) {
			break; // a truncated last page
		}
		// Bit 0 marks a page that continues a packet from the previous page; otherwise start fresh.
		if (!(headerType & 0x01)) {
			packet.clear();
		}

		for (size_t i = 0; i < segmentCount && ok; i++) {
			packet.insert(packet.end(), bytes + dataPos, bytes + dataPos + segments[i]);
			dataPos += segments[i];
			if (segments[i] < 255) {
				handlePacket();
				packet.clear();
			}
		}
		pos = dataPos;
	}

	if (decoder) {
		opus_decoder_destroy(decoder);
	}
	return ok && !pcm.empty();
}

} // namespace OggOpus
} // namespace Utils
