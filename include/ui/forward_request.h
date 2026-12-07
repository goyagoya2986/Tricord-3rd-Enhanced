#ifndef FORWARD_REQUEST_H
#define FORWARD_REQUEST_H

#include <string>

namespace UI {

// The message being forwarded while the person picks where it goes. The chat screen sets it and opens the
// channel list, which sends the message to the channel that is chosen and clears it again.
struct ForwardRequest {
	static inline bool active = false;
	static inline std::string channelId;
	static inline std::string messageId;

	static void begin(const std::string &channel, const std::string &message) {
		channelId = channel;
		messageId = message;
		active = true;
	}
	static void clear() {
		active = false;
		channelId.clear();
		messageId.clear();
	}
};

} // namespace UI

#endif // FORWARD_REQUEST_H
