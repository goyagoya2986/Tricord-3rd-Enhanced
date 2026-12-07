#ifndef OGG_OPUS_H
#define OGG_OPUS_H

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

struct OpusDecoder;

namespace Utils {

// Reads an Ogg Opus file (mono or stereo) a little at a time, as mono PCM at a rate Opus supports
// (8000, 12000, 16000, 24000 or 48000). It decodes only what read() asks for, so a long file never has
// to be decoded into memory all at once.
class OggOpusReader {
  public:
	OggOpusReader() = default;
	~OggOpusReader();
	OggOpusReader(const OggOpusReader &) = delete;
	OggOpusReader &operator=(const OggOpusReader &) = delete;

	// `data` must stay alive and unchanged while the reader is used.
	// Returns false if it is not an Ogg Opus file this reader supports.
	bool open(const std::string &data, int sampleRate);

	// Writes up to maxSamples samples to `out` and returns how many. Returns 0 at the end of the file.
	size_t read(int16_t *out, size_t maxSamples);

  private:
	bool nextPacket();
	bool readPageHeader();
	bool decodePacket();

	const uint8_t *bytes = nullptr;
	size_t size = 0;
	size_t pos = 0; // start of the next Ogg page

	// The page being read: where its segment table is, and how far through it we are.
	const uint8_t *segments = nullptr;
	size_t segmentCount = 0;
	size_t segmentIndex = 0;
	size_t dataPos = 0;

	std::vector<uint8_t> packet;
	int packetIndex = 0;
	bool finished = false;

	OpusDecoder *decoder = nullptr;
	int channels = 0;
	int sampleRate = 0;
	int skip = 0;
	int maxFrameSamples = 0;
	std::vector<int16_t> frame;

	// Samples that were decoded but did not fit in the caller's buffer yet.
	std::vector<int16_t> leftover;
	size_t leftoverPos = 0;
};

} // namespace Utils

#endif // OGG_OPUS_H
