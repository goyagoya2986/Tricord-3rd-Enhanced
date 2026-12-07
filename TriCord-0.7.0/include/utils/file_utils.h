#pragma once
#include <string>
#include <vector>

namespace Utils {
namespace File {

std::vector<char> readFile(const std::string &path);
std::vector<unsigned char> readFileBinary(const std::string &path);
bool writeFile(const std::string &path, const std::vector<unsigned char> &data);
bool writeFile(const std::string &path, const std::string &data);

// MIME type of an image Discord accepts (png, jpg/jpeg, gif, webp), judged by extension.
// Returns "" for anything else.
std::string imageMimeType(const std::string &path);
// MIME type of a video Discord can preview (mp4, mov, webm), judged by extension. "" for anything else.
std::string videoMimeType(const std::string &path);
// Image or video: the files that can be sent from the picker. "" for anything else.
std::string uploadMimeType(const std::string &path);
// The part of the path after the last '/'.
std::string baseName(const std::string &path);

} // namespace File
} // namespace Utils
