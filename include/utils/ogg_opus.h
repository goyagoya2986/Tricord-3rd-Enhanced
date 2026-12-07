#ifndef OGG_OPUS_H
#define OGG_OPUS_H

#include <cstdint>
#include <string>
#include <vector>

namespace Utils {
namespace OggOpus {

// Decodes an Ogg Opus file (mono or stereo) to mono PCM at `sampleRate`, which Opus must support
// (8000, 12000, 16000, 24000 or 48000). Stops after `maxSeconds` of audio.
// Returns false if the data is not a usable Ogg Opus file.
bool decode(const std::string &data, int sampleRate, int maxSeconds, std::vector<int16_t> &pcm);

} // namespace OggOpus
} // namespace Utils

#endif // OGG_OPUS_H
