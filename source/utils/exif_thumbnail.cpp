#include "utils/exif_thumbnail.h"
#include <cstdint>
#include <cstring>

namespace Utils {
namespace Image {

namespace {

struct Reader {
	const unsigned char *base;
	size_t size;
	bool bigEndian;

	bool has(size_t offset, size_t length) const { return offset <= size && length <= size - offset; }
	uint16_t u16(size_t offset) const {
		return bigEndian ? (uint16_t)((base[offset] << 8) | base[offset + 1])
		                 : (uint16_t)(base[offset] | (base[offset + 1] << 8));
	}
	uint32_t u32(size_t offset) const {
		return bigEndian ? ((uint32_t)base[offset] << 24) | ((uint32_t)base[offset + 1] << 16) |
		                       ((uint32_t)base[offset + 2] << 8) | base[offset + 3]
		                 : ((uint32_t)base[offset + 3] << 24) | ((uint32_t)base[offset + 2] << 16) |
		                       ((uint32_t)base[offset + 1] << 8) | base[offset];
	}
};

// `tiff` is the EXIF data starting at its byte-order mark. The thumbnail is described by the second
// image directory (IFD1): where it starts and how long it is, both counted from the start of `tiff`.
bool readThumbnail(const unsigned char *tiff, size_t tiffSize, std::string &thumbnail) {
	if (tiffSize < 8) {
		return false;
	}
	Reader r{tiff, tiffSize, false};
	if (tiff[0] == 'M' && tiff[1] == 'M') {
		r.bigEndian = true;
	} else if (!(tiff[0] == 'I' && tiff[1] == 'I')) {
		return false;
	}
	if (r.u16(2) != 42) {
		return false;
	}

	// Skip image directory 0 to reach the pointer to directory 1.
	size_t ifd0 = r.u32(4);
	if (!r.has(ifd0, 2)) {
		return false;
	}
	const size_t count0 = r.u16(ifd0);
	const size_t nextPointer = ifd0 + 2 + count0 * 12;
	if (!r.has(nextPointer, 4)) {
		return false;
	}
	const size_t ifd1 = r.u32(nextPointer);
	if (ifd1 == 0 || !r.has(ifd1, 2)) {
		return false;
	}

	const size_t count1 = r.u16(ifd1);
	if (!r.has(ifd1 + 2, count1 * 12)) {
		return false;
	}
	uint32_t offset = 0;
	uint32_t length = 0;
	for (size_t i = 0; i < count1; i++) {
		const size_t entry = ifd1 + 2 + i * 12;
		const uint16_t tag = r.u16(entry);
		if (tag == 0x0201) {
			offset = r.u32(entry + 8);
		} else if (tag == 0x0202) {
			length = r.u32(entry + 8);
		}
	}
	if (offset == 0 || length < 4 || !r.has(offset, length)) {
		return false;
	}
	// A JPEG always starts with FF D8.
	if (tiff[offset] != 0xFF || tiff[offset + 1] != 0xD8) {
		return false;
	}
	thumbnail.assign(reinterpret_cast<const char *>(tiff + offset), length);
	return true;
}

} // namespace

bool extractExifThumbnail(const unsigned char *data, size_t size, std::string &thumbnail) {
	if (size < 4 || data[0] != 0xFF || data[1] != 0xD8) {
		return false;
	}
	size_t pos = 2;
	while (pos + 4 <= size && data[pos] == 0xFF) {
		const unsigned char marker = data[pos + 1];
		// Start of scan or end of image: the metadata segments are behind us.
		if (marker == 0xDA || marker == 0xD9) {
			break;
		}
		const size_t length = ((size_t)data[pos + 2] << 8) | data[pos + 3];
		if (length < 2 || pos + 2 + length > size) {
			break;
		}
		if (marker == 0xE1 && length >= 8 && memcmp(data + pos + 4, "Exif\0\0", 6) == 0) {
			return readThumbnail(data + pos + 10, length - 8, thumbnail);
		}
		pos += 2 + length;
	}
	return false;
}

} // namespace Image
} // namespace Utils
