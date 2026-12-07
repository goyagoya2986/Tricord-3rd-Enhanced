#include "utils/file_utils.h"
#include <cctype>
#include <string>
#include <sys/stat.h>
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

std::string safeFileName(const std::string &name, size_t maxBytes) {
	std::string clean;
	for (char c : name) {
		const unsigned char u = (unsigned char)c;
		if (u < 0x20 || c == '\\' || c == '/' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' ||
		    c == '>' || c == '|') {
			clean += '_';
		} else {
			clean += c;
		}
	}
	while (!clean.empty() && (clean.back() == '.' || clean.back() == ' ')) {
		clean.pop_back();
	}
	if (clean.empty() || clean == "." || clean == "..") {
		clean = "file";
	}

	if (clean.size() > maxBytes) {
		// Keep the extension, cut the middle, and do not cut inside a UTF-8 character.
		const size_t dot = clean.find_last_of('.');
		std::string ext = (dot != std::string::npos && clean.size() - dot <= 8) ? clean.substr(dot) : "";
		size_t keep = maxBytes - ext.size();
		while (keep > 0 && ((unsigned char)clean[keep] & 0xC0) == 0x80) {
			keep--;
		}
		clean = clean.substr(0, keep) + ext;
	}
	return clean;
}

std::string uniquePath(const std::string &dir, const std::string &fileName) {
	auto exists = [](const std::string &path) {
		FILE *f = fopen(path.c_str(), "rb");
		if (f) {
			fclose(f);
			return true;
		}
		return false;
	};

	std::string path = dir + fileName;
	if (!exists(path)) {
		return path;
	}
	const size_t dot = fileName.find_last_of('.');
	const std::string stem = (dot == std::string::npos || dot == 0) ? fileName : fileName.substr(0, dot);
	const std::string ext = (dot == std::string::npos || dot == 0) ? "" : fileName.substr(dot);
	for (int i = 1; i < 1000; i++) {
		path = dir + stem + " (" + std::to_string(i) + ")" + ext;
		if (!exists(path)) {
			return path;
		}
	}
	return path;
}

std::string saveDirectory() {
	const std::string root = "sdmc:/TriCord/";
	const std::string dir = root + "saved/";
#ifdef __3DS__
	mkdir(root.c_str(), 0777);
	mkdir(dir.c_str(), 0777);
#endif
	return dir;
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
