#ifndef EXPRESSION_PICKER_H
#define EXPRESSION_PICKER_H

#include "discord/types.h"
#include <citro2d.h>
#include <functional>
#include <string>
#include <vector>

namespace UI {

// Lets the person choose a custom emoji or a sticker: the ones of the current server, and Discord's own
// sticker packs. It takes over both screens while it is open. Emoji can be sent as a message or used as a
// reaction; stickers are sent.
class ExpressionPicker {
  public:
	struct Actions {
		// An emoji sent as a message of its own. `content` is the text of the message.
		std::function<void(const std::string &content)> sendText;
		std::function<void(const Discord::Sticker &sticker)> sendSticker;
		// Adds (or takes back) a reaction on the message the picker was opened for.
		std::function<void(const Discord::Emoji &emoji)> react;
	};

	// `guildId` is empty in a direct message, where there are no server emoji or stickers to offer.
	void open(const std::string &guildId, bool canReact, Actions actions);
	void close() { opened = false; }
	bool isOpen() const { return opened; }

	void update(u32 kDown, u32 kHeld);
	void renderTop();
	void renderBottom();

  private:
	struct Tab {
		std::string title;
		std::vector<Discord::Emoji> emojis;
		std::vector<Discord::Sticker> stickers;
		bool loading = false;
		bool failed = false;
		size_t size() const { return emojis.empty() ? stickers.size() : emojis.size(); }
		bool isEmoji() const { return !emojis.empty() || stickers.empty(); }
	};

	static constexpr int VISIBLE_ROWS = 6;

	bool opened = false;
	bool canReact = false;
	std::string guildId;
	Actions actions;

	std::vector<Tab> tabs;
	unsigned builtVersion = 0;
	bool built = false;
	int tabIndex = 0;
	int selected = 0;
	int first = 0;
	int repeatTimer = 0;

	void startFetches();
	void rebuildTabs();
	void moveSelection(int step);
	void switchTab(int step);
	void activate(bool asReaction);
	const Tab *currentTab() const;
};

} // namespace UI

#endif // EXPRESSION_PICKER_H
