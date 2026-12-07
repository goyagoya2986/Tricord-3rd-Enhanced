#ifndef EXIF_THUMBNAIL_H
#define EXIF_THUMBNAIL_H

#include <cstddef>
#include <string>

namespace Utils {
namespace Image {

// Cameras and phones store a small JPEG preview inside a JPEG file's EXIF data. This finds it, so a
// large photo can be previewed without decoding the whole picture. Returns false if there is none.
bool extractExifThumbnail(const unsigned char *data, size_t size, std::string &thumbnail);

} // namespace Image
} // namespace Utils

#endif // EXIF_THUMBNAIL_H
