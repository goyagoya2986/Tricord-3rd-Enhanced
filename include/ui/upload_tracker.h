#ifndef UPLOAD_TRACKER_H
#define UPLOAD_TRACKER_H

#include <algorithm>
#include <mutex>
#include <string>
#include <vector>

namespace UI {

// Uploads that are still being sent. A chat screen only lives while it is open, but an upload goes on
// after the screen is left, so this list is how a chat screen opened later learns about it.
struct UploadTracker {
	struct Entry {
		std::string nonce;
		std::string channelId;
		std::string fileName;
	};

	static void add(const Entry &entry) {
		std::lock_guard<std::mutex> lock(mutex());
		entries().push_back(entry);
	}

	static void remove(const std::string &nonce) {
		std::lock_guard<std::mutex> lock(mutex());
		auto &list = entries();
		list.erase(std::remove_if(list.begin(), list.end(), [&](const Entry &e) { return e.nonce == nonce; }),
		           list.end());
	}

	static bool contains(const std::string &nonce) {
		std::lock_guard<std::mutex> lock(mutex());
		for (const Entry &e : entries()) {
			if (e.nonce == nonce) {
				return true;
			}
		}
		return false;
	}

	static std::vector<Entry> inChannel(const std::string &channelId) {
		std::lock_guard<std::mutex> lock(mutex());
		std::vector<Entry> found;
		for (const Entry &e : entries()) {
			if (e.channelId == channelId) {
				found.push_back(e);
			}
		}
		return found;
	}

  private:
	static std::mutex &mutex() {
		static std::mutex m;
		return m;
	}
	static std::vector<Entry> &entries() {
		static std::vector<Entry> list;
		return list;
	}
};

} // namespace UI

#endif // UPLOAD_TRACKER_H
