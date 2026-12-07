#include "utils/ogg_opus.h"
#include <algorithm>
#include <cstring>
#include <opus.h>

namespace Utils {

OggOpusReader::~OggOpusReader() {
	if (decoder) {
		opus_decoder_destroy(decoder);
	}
}

bool OggOpusReader::open(const std::string &data, int rate) {
	bytes = reinterpret_cast<const uint8_t *>(data.data());
	size = data.size();
	sampleRate = rate;
	pos = 0;
	segmentCount = 0;
	segmentIndex = 0;
	packetIndex = 0;
	finished = false;

	// The first packet is "OpusHead": version, channel count, pre-skip, input rate, gain, mapping family.
	if (!nextPacket() || packet.size() < 19 || memcmp(packet.data(), "OpusHead", 8) != 0) {
		return false;
	}
	channels = packet[9];
	// Only plain mono or stereo is supported, which is what Discord produces.
	if ((channels != 1 && channels != 2) || packet[18] != 0) {
		return false;
	}
	skip = (packet[10] | (packet[11] << 8)) * sampleRate / 48000;

	int err = 0;
	decoder = opus_decoder_create(sampleRate, channels, &err);
	if (!decoder || err != OPUS_OK) {
		decoder = nullptr;
		return false;
	}
	// The longest frame Opus can produce is 120 ms.
	maxFrameSamples = sampleRate * 120 / 1000;
	frame.assign((size_t)maxFrameSamples * channels, 0);

	// The second packet is "OpusTags", which holds nothing we need.
	if (!nextPacket()) {
		return false;
	}
	return true;
}

bool OggOpusReader::readPageHeader() {
	if (pos + 27 > size || memcmp(bytes + pos, "OggS", 4) != 0) {
		return false;
	}
	const uint8_t headerType = bytes[pos + 5];
	const size_t count = bytes[pos + 26];
	if (pos + 27 + count > size) {
		return false;
	}
	size_t pageBytes = 0;
	for (size_t i = 0; i < count; i++) {
		pageBytes += bytes[pos + 27 + i];
	}
	if (pos + 27 + count + pageBytes > size) {
		return false; // a truncated last page
	}

	segments = bytes + pos + 27;
	segmentCount = count;
	segmentIndex = 0;
	dataPos = pos + 27 + count;
	pos = dataPos + pageBytes;

	// Bit 0 marks a page that continues a packet from the page before; any other page starts fresh.
	if (!(headerType & 0x01)) {
		packet.clear();
	}
	return true;
}

// Fills `packet` with the next complete packet. Returns false at the end of the file.
bool OggOpusReader::nextPacket() {
	if (finished) {
		return false;
	}
	packet.clear();
	for (;;) {
		if (segmentIndex >= segmentCount) {
			if (!readPageHeader()) {
				finished = true;
				return false;
			}
			continue;
		}
		const size_t length = segments[segmentIndex++];
		packet.insert(packet.end(), bytes + dataPos, bytes + dataPos + length);
		dataPos += length;
		// A segment shorter than 255 bytes ends the packet.
		if (length < 255) {
			packetIndex++;
			return true;
		}
	}
}

// Decodes one audio packet into `leftover`. Returns false at the end of the file.
bool OggOpusReader::decodePacket() {
	if (!nextPacket()) {
		return false;
	}
	const int decoded =
	    opus_decode(decoder, packet.data(), (opus_int32)packet.size(), frame.data(), maxFrameSamples, 0);
	if (decoded < 0) {
		return true; // skip a damaged packet and keep going
	}

	leftover.clear();
	leftoverPos = 0;
	for (int i = 0; i < decoded; i++) {
		int value = frame[(size_t)i * channels];
		if (channels == 2) {
			value = (value + frame[(size_t)i * 2 + 1]) / 2;
		}
		if (skip > 0) {
			skip--;
			continue;
		}
		leftover.push_back((int16_t)value);
	}
	return true;
}

size_t OggOpusReader::read(int16_t *out, size_t maxSamples) {
	size_t written = 0;
	while (written < maxSamples && decoder) {
		if (leftoverPos < leftover.size()) {
			const size_t count = std::min(maxSamples - written, leftover.size() - leftoverPos);
			memcpy(out + written, leftover.data() + leftoverPos, count * sizeof(int16_t));
			leftoverPos += count;
			written += count;
			continue;
		}
		if (!decodePacket()) {
			break;
		}
	}
	return written;
}

} // namespace Utils
