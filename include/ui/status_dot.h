#ifndef STATUS_DOT_H
#define STATUS_DOT_H

#include "core/i18n.h"
#include "discord/types.h"
#include "ui/screen_manager.h"
#include <string>

namespace UI {

// Discord's colors for the four statuses. "Invisible" looks the same as offline to other people.
inline u32 statusColor(Discord::UserStatus status) {
	switch (status) {
	case Discord::UserStatus::ONLINE:
		return C2D_Color32(67, 181, 129, 255);
	case Discord::UserStatus::IDLE:
		return C2D_Color32(250, 166, 26, 255);
	case Discord::UserStatus::DND:
		return C2D_Color32(240, 71, 71, 255);
	default:
		return C2D_Color32(116, 127, 141, 255);
	}
}

// The status as a word, for the screens that have room to write it out.
inline std::string statusText(Discord::UserStatus status) {
	switch (status) {
	case Discord::UserStatus::ONLINE:
		return TR("status.online");
	case Discord::UserStatus::IDLE:
		return TR("status.idle");
	case Discord::UserStatus::DND:
		return TR("status.dnd");
	default:
		return TR("status.offline");
	}
}

// A small colored dot with a ring in `ringColor` (the color of what is behind it), so it stays readable
// on top of an avatar. Nothing is drawn for UNKNOWN, which is how a person who is not a friend appears.
inline void drawStatusDot(float centerX, float centerY, float z, Discord::UserStatus status, u32 ringColor) {
	if (status == Discord::UserStatus::UNKNOWN) {
		return;
	}
	drawCircle(centerX, centerY, z, 5.5f, ringColor);
	drawCircle(centerX, centerY, z + 0.01f, 3.8f, statusColor(status));
}

} // namespace UI

#endif // STATUS_DOT_H
