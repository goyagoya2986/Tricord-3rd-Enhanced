#include "utils/file_utils.h"
#include <cctype>
#include <cstdio>
#include <vector>

namespace Utils {
namespace File {

std::vector<char> readFile(const std::string &path) {
	FILE *fp = fopen(path.c_str(), "r");
	if (!fp) {
		return {};
	}

	fseek(fp, 0, SEEK_END);
	size_t size = ftell(fp);
	fseek(fp, 0, SEEK_SET);

	std::vector<char> buffer(size + 1);
	if (size > 0) {
		fread(buffer.data(), 1, size, fp);
	}
	buffer[size] = '\0';
	fclose(fp);
	return buffer;
}

std::vector<unsigned char> readFileBinary(const std::string &path) {
	FILE *fp = fopen(path.c_str(), "rb");
	if (!fp) {
		return {};
	}

	fseek(fp, 0, SEEK_END);
	size_t size = ftell(fp);
	fseek(fp, 0, SEEK_SET);

	std::vector<unsigned char> buffer(size);
	if (size > 0) {
		fread(buffer.data(), 1, size, fp);
	}
	fclose(fp);
	return buffer;
}

bool writeFile(const std::string &path, const std::vector<unsigned char> &data) {
	FILE *fp = fopen(path.c_str(), "wb");
	if (!fp) {
		return false;
	}
	fwrite(data.data(), 1, data.size(), fp);
	fclose(fp);
	return true;
}

bool writeFile(const std::string &path, const std::string &data) {
	FILE *fp = fopen(path.c_str(), "w");
	if (!fp) {
		return false;
	}
	fputs(data.c_str(), fp);
	fclose(fp);
	return true;
}

std::string baseName(const std::string &path) {
	const size_t slash = path.find_last_of('/');
	return slash == std::string::npos ? path : path.substr(slash + 1);
}

namespace {

// The lower-case extension of the file name, or "" if there is none.
std::string extensionOf(const std::string &path) {
	const size_t dot = path.find_last_of('.');
	if (dot == std::string::npos || path.find('/', dot) != std::string::npos) {
		return "";
	}
	std::string ext = path.substr(dot + 1);
	for (char &c : ext) {
		c = (char)tolower((unsigned char)c);
	}
	return ext;
}

} // namespace

std::string videoMimeType(const std::string &path) {
	const std::string ext = extensionOf(path);
	if (ext == "mp4" || ext == "m4v") {
		return "video/mp4";
	}
	if (ext == "mov") {
		return "video/quicktime";
	}
	if (ext == "webm") {
		return "video/webm";
	}
	return "";
}

std::string uploadMimeType(const std::string &path) {
	const std::string image = imageMimeType(path);
	return image.empty() ? videoMimeType(path) : image;
}

std::string imageMimeType(const std::string &path) {
	const std::string ext = extensionOf(path);
	if (ext == "png") {
		return "image/png";
	}
	if (ext == "jpg" || ext == "jpeg") {
		return "image/jpeg";
	}
	if (ext == "gif") {
		return "image/gif";
	}
	if (ext == "webp") {
		return "image/webp";
	}
	return "";
}

} // namespace File
} // namespace Utils
