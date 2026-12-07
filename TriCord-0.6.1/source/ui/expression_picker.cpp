#include "ui/expression_picker.h"
#include "core/i18n.h"
#include "discord/discord_client.h"
#include "ui/emoji_manager.h"
#include "ui/image_manager.h"
#include "ui/screen_manager.h"
#include <algorithm>
#include <map>
#include <mutex>

namespace UI {

namespace {

constexpr int REPEAT_FIRST_FRAMES = 20;
constexpr int REPEAT_NEXT_FRAMES = 4;
constexpr int PREVIEW_DIM = 128;
constexpr int STICKER_FORMAT_APNG = 2;
constexpr int STICKER_FORMAT_LOTTIE = 3;
constexpr int STICKER_FORMAT_GIF = 4;

// What has been fetched so far. Requests finish on a network thread, so everything here is behind a lock,
// and `version` changes whenever the data does so that the picker knows to rebuild its tabs.
enum class Fetch { NONE, LOADING, READY, FAILED };

struct GuildData {
	Fetch emojiState = Fetch::NONE;
	Fetch stickerState = Fetch::NONE;
	std::vector<Discord::Emoji> emojis;
	std::vector<Discord::Sticker> stickers;
};

std::mutex cacheMutex;
std::map<std::string, GuildData> guildCache;
Fetch packsState = Fetch::NONE;
std::vector<Discord::StickerPack> packs;
unsigned cacheVersion = 1;

// The same address the chat uses for the stickers in messages, so a sticker seen there is already cached.
std::string stickerUrl(const Discord::Sticker &sticker) {
	const char *ext = sticker.format_type == STICKER_FORMAT_LOTTIE ? ".json"
	                  : sticker.format_type == STICKER_FORMAT_GIF  ? ".gif"
	                                                               : ".png";
	return "https://cdn.discordapp.com/stickers/" + sticker.id + ext;
}

bool drawCustomEmoji(const Discord::Emoji &emoji, float x, float y, float box, float z) {
	EmojiManager &mgr = EmojiManager::getInstance();
	const EmojiManager::EmojiInfo info = mgr.getEmojiInfo(emoji.id, emoji.animated);
	if (info.tex && info.originalW > 0 && info.originalH > 0) {
		const float uMax = (float)info.originalW / info.tex->width;
		const float vMax = (float)info.originalH / info.tex->height;
		Tex3DS_SubTexture subtex = {(u16)info.originalW, (u16)info.originalH, 0.0f, 1.0f, uMax, 1.0f - vMax};
		const float scale = std::min(box / info.originalW, box / info.originalH);
		const float dx = x + (box - info.originalW * scale) / 2.0f;
		const float dy = y + (box - info.originalH * scale) / 2.0f;
		C2D_DrawImageAt({info.tex, &subtex}, dx, dy, z, nullptr, scale, scale);
		ImageManager::getInstance().markDrawn(info.animation);
		return true;
	}
	mgr.prefetchEmoji(emoji.id, emoji.animated);
	return false;
}

} // namespace

void ExpressionPicker::open(const std::string &guild, bool reactAllowed, Actions callbacks) {
	opened = true;
	canReact = reactAllowed;
	guildId = (guild == "DM" || guild == "@me") ? "" : guild;
	actions = std::move(callbacks);
	tabIndex = 0;
	selected = 0;
	first = 0;
	built = false;
	startFetches();
	rebuildTabs();
}

void ExpressionPicker::startFetches() {
	auto &client = Discord::DiscordClient::getInstance();
	std::lock_guard<std::mutex> lock(cacheMutex);

	if (!guildId.empty()) {
		GuildData &data = guildCache[guildId];
		if (data.emojiState == Fetch::NONE || data.emojiState == Fetch::FAILED) {
			data.emojiState = Fetch::LOADING;
			const std::string id = guildId;
			client.fetchGuildEmojis(id, [id](bool ok, std::vector<Discord::Emoji> list) {
				std::lock_guard<std::mutex> inner(cacheMutex);
				GuildData &d = guildCache[id];
				d.emojis = std::move(list);
				d.emojiState = ok ? Fetch::READY : Fetch::FAILED;
				cacheVersion++;
			});
		}
		if (data.stickerState == Fetch::NONE || data.stickerState == Fetch::FAILED) {
			data.stickerState = Fetch::LOADING;
			const std::string id = guildId;
			client.fetchGuildStickers(id, [id](bool ok, std::vector<Discord::Sticker> list) {
				std::lock_guard<std::mutex> inner(cacheMutex);
				GuildData &d = guildCache[id];
				d.stickers = std::move(list);
				d.stickerState = ok ? Fetch::READY : Fetch::FAILED;
				cacheVersion++;
			});
		}
	}

	if (packsState == Fetch::NONE || packsState == Fetch::FAILED) {
		packsState = Fetch::LOADING;
		client.fetchStickerPacks([](bool ok, std::vector<Discord::StickerPack> list) {
			std::lock_guard<std::mutex> inner(cacheMutex);
			packs = std::move(list);
			packsState = ok ? Fetch::READY : Fetch::FAILED;
			cacheVersion++;
		});
	}
}

// Builds the tabs from what has been fetched. Tabs for things that are empty are left out, once their
// request has finished; while it is running the tab shows "Loading...".
void ExpressionPicker::rebuildTabs() {
	std::lock_guard<std::mutex> lock(cacheMutex);
	builtVersion = cacheVersion;

	std::vector<Tab> fresh;
	if (!guildId.empty()) {
		const GuildData &data = guildCache[guildId];
		if (data.emojiState == Fetch::LOADING || data.emojiState == Fetch::FAILED || !data.emojis.empty()) {
			Tab tab;
			tab.title = TR("expression.tab.emoji");
			tab.emojis = data.emojis;
			tab.loading = data.emojiState == Fetch::LOADING;
			tab.failed = data.emojiState == Fetch::FAILED;
			fresh.push_back(std::move(tab));
		}
		if (data.stickerState == Fetch::LOADING || data.stickerState == Fetch::FAILED || !data.stickers.empty()) {
			Tab tab;
			tab.title = TR("expression.tab.stickers");
			tab.stickers = data.stickers;
			tab.loading = data.stickerState == Fetch::LOADING;
			tab.failed = data.stickerState == Fetch::FAILED;
			fresh.push_back(std::move(tab));
		}
	}
	if (packsState == Fetch::LOADING || packsState == Fetch::FAILED) {
		Tab tab;
		tab.title = TR("expression.tab.packs");
		tab.loading = packsState == Fetch::LOADING;
		tab.failed = packsState == Fetch::FAILED;
		fresh.push_back(std::move(tab));
	}
	for (const Discord::StickerPack &pack : packs) {
		Tab tab;
		tab.title = pack.name;
		tab.stickers = pack.stickers;
		fresh.push_back(std::move(tab));
	}

	// Keep the same tab selected if the list changed under it.
	const std::string currentTitle = (built && tabIndex < (int)tabs.size()) ? tabs[tabIndex].title : "";
	tabs = std::move(fresh);
	if (built && !currentTitle.empty()) {
		for (size_t i = 0; i < tabs.size(); i++) {
			if (tabs[i].title == currentTitle) {
				tabIndex = (int)i;
				break;
			}
		}
	}
	tabIndex = std::clamp(tabIndex, 0, std::max(0, (int)tabs.size() - 1));
	const Tab *tab = currentTab();
	if (tab) {
		selected = std::clamp(selected, 0, std::max(0, (int)tab->size() - 1));
	}
	built = true;
}

const ExpressionPicker::Tab *ExpressionPicker::currentTab() const {
	return (tabIndex >= 0 && tabIndex < (int)tabs.size()) ? &tabs[tabIndex] : nullptr;
}

void ExpressionPicker::moveSelection(int step) {
	const Tab *tab = currentTab();
	if (!tab || tab->size() == 0) {
		return;
	}
	const int total = (int)tab->size();
	selected = std::clamp(selected + step, 0, total - 1);
	if (selected < first) {
		first = selected;
	} else if (selected >= first + VISIBLE_ROWS) {
		first = selected - VISIBLE_ROWS + 1;
	}
}

void ExpressionPicker::switchTab(int step) {
	if (tabs.empty()) {
		return;
	}
	tabIndex = (tabIndex + step + (int)tabs.size()) % (int)tabs.size();
	selected = 0;
	first = 0;
}

void ExpressionPicker::activate(bool asReaction) {
	const Tab *tab = currentTab();
	if (!tab || selected < 0 || selected >= (int)tab->size()) {
		return;
	}
	if (tab->isEmoji() && !tab->emojis.empty()) {
		const Discord::Emoji emoji = tab->emojis[selected];
		close();
		if (asReaction) {
			if (canReact && actions.react) {
				actions.react(emoji);
			}
		} else if (actions.sendText) {
			actions.sendText(std::string(emoji.animated ? "<a:" : "<:") + emoji.name + ":" + emoji.id + ">");
		}
	} else if (!asReaction && !tab->stickers.empty() && actions.sendSticker) {
		const Discord::Sticker sticker = tab->stickers[selected];
		close();
		actions.sendSticker(sticker);
	}
}

void ExpressionPicker::update(u32 kDown, u32 kHeld) {
	if (!opened) {
		return;
	}
	bool changed;
	{
		std::lock_guard<std::mutex> lock(cacheMutex);
		changed = builtVersion != cacheVersion;
	}
	if (changed) {
		rebuildTabs();
	}

	if (kDown & KEY_B) {
		close();
		return;
	}
	if (kDown & KEY_L) {
		switchTab(-1);
	}
	if (kDown & KEY_R) {
		switchTab(1);
	}
	if (kDown & KEY_A) {
		activate(false);
		return;
	}
	if (kDown & KEY_X) {
		activate(true);
		return;
	}
	if (kDown & KEY_LEFT) {
		moveSelection(-VISIBLE_ROWS);
	}
	if (kDown & KEY_RIGHT) {
		moveSelection(VISIBLE_ROWS);
	}

	int step = 0;
	if (kDown & (KEY_UP | KEY_DOWN)) {
		repeatTimer = REPEAT_FIRST_FRAMES;
		step = (kDown & KEY_DOWN) ? 1 : -1;
	} else if (kHeld & (KEY_UP | KEY_DOWN)) {
		if (--repeatTimer <= 0) {
			repeatTimer = REPEAT_NEXT_FRAMES;
			step = (kHeld & KEY_DOWN) ? 1 : -1;
		}
	}
	if (step != 0) {
		moveSelection(step);
	}
}

void ExpressionPicker::renderTop() {
	C2D_DrawRectSolid(0, 0, 0.0f, 400, 240, ScreenManager::colorBackgroundDark());

	const Tab *tab = currentTab();
	if (!tab || tab->size() == 0 || selected < 0 || selected >= (int)tab->size()) {
		std::string message = TR("expression.empty");
		if (tab && tab->loading) {
			message = TR("common.loading");
		} else if (tab && tab->failed) {
			message = TR("expression.failed");
		}
		drawCenteredText(110.0f, 0.5f, 0.5f, 0.5f, ScreenManager::colorTextMuted(), message, 400.0f);
		return;
	}

	std::string name;
	if (!tab->emojis.empty()) {
		const Discord::Emoji &emoji = tab->emojis[selected];
		name = ":" + emoji.name + ":";
		if (!drawCustomEmoji(emoji, 136.0f, 40.0f, 128.0f, 0.5f)) {
			drawCenteredText(100.0f, 0.5f, 0.5f, 0.5f, ScreenManager::colorTextMuted(), TR("common.loading"), 400.0f);
		}
	} else {
		const Discord::Sticker &sticker = tab->stickers[selected];
		name = sticker.name;
		const std::string url = stickerUrl(sticker);
		const ImageManager::ImageInfo info = ImageManager::getInstance().getImageInfo(url);
		if (info.tex && info.originalW > 0 && info.originalH > 0) {
			const float box = 160.0f;
			const float scale = std::min(box / info.originalW, box / info.originalH);
			const float w = info.originalW * scale;
			const float h = info.originalH * scale;
			const float u = (float)info.originalW / info.tex->width;
			const float v = (float)info.originalH / info.tex->height;
			Tex3DS_SubTexture subtex = {(u16)info.originalW, (u16)info.originalH, 0.0f, 1.0f, u, 1.0f - v};
			C2D_DrawImageAt({info.tex, &subtex}, (400.0f - w) / 2.0f, 28.0f + (box - h) / 2.0f, 0.5f, nullptr, scale,
			                scale);
			if (info.animation) {
				ImageManager::getInstance().markDrawn(info.animation);
			}
		} else if (info.failed) {
			drawCenteredText(100.0f, 0.5f, 0.5f, 0.5f, ScreenManager::colorError(), TR("expression.failed"), 400.0f);
		} else {
			ImageManager::getInstance().prefetch(url, PREVIEW_DIM, PREVIEW_DIM, Network::RequestPriority::INTERACTIVE);
			drawCenteredText(100.0f, 0.5f, 0.5f, 0.5f, ScreenManager::colorTextMuted(), TR("common.loading"), 400.0f);
		}
	}
	drawCenteredText(206.0f, 0.5f, 0.5f, 0.5f, ScreenManager::colorText(), name, 400.0f);
}

void ExpressionPicker::renderBottom() {
	C2D_DrawRectSolid(0, 0, 0.0f, 320, 240, ScreenManager::colorBackgroundDark());

	const Tab *tab = currentTab();

	// The tab name, to the right of the launcher button in the top left corner.
	std::string title = tab ? tab->title : TR("expression.empty");
	while (title.size() > 1 && measureText(title, 0.45f, 0.45f) > 220.0f) {
		title.pop_back();
		while (!title.empty() && ((unsigned char)title.back() & 0xC0) == 0x80) {
			title.pop_back();
		}
	}
	drawText(44.0f, 10.0f, 0.5f, 0.45f, 0.45f, ScreenManager::colorText(), title);
	if (tabs.size() > 1) {
		drawText(270.0f, 10.0f, 0.5f, 0.4f, 0.4f, ScreenManager::colorTextMuted(),
		         std::to_string(tabIndex + 1) + "/" + std::to_string(tabs.size()));
	}

	if (tab && tab->size() > 0) {
		const float rowH = 28.0f;
		float y = 34.0f;
		const int last = std::min((int)tab->size(), first + VISIBLE_ROWS);
		for (int i = first; i < last; i++) {
			const bool isSelected = (i == selected);
			drawRoundedRect(10.0f, y, 0.5f, 300.0f, rowH - 3.0f, 6.0f,
			                isSelected ? ScreenManager::colorBackgroundLight() : ScreenManager::colorBackground());
			float textX = 20.0f;
			std::string label;
			if (!tab->emojis.empty()) {
				const Discord::Emoji &emoji = tab->emojis[i];
				drawCustomEmoji(emoji, 16.0f, y + 2.0f, rowH - 7.0f, 0.55f);
				textX = 20.0f + rowH;
				label = ":" + emoji.name + ":";
			} else {
				label = tab->stickers[i].name;
			}
			drawText(textX, y + 6.0f, 0.55f, 0.45f, 0.45f,
			         isSelected ? ScreenManager::colorText() : ScreenManager::colorTextMuted(), label);
			y += rowH;
		}
	} else {
		std::string message = TR("expression.empty");
		if (tab && tab->loading) {
			message = TR("common.loading");
		} else if (tab && tab->failed) {
			message = TR("expression.failed");
		}
		drawCenteredText(110.0f, 0.5f, 0.5f, 0.5f, ScreenManager::colorTextMuted(), message, 320.0f);
	}

	std::string hints = "\uE000: " + TR("expression.send");
	if (tab && !tab->emojis.empty() && canReact) {
		hints += "  \uE002: " + TR("expression.react");
	}
	if (tabs.size() > 1) {
		hints += "  \uE004\uE005: " + TR("expression.tab");
	}
	hints += "  \uE001: " + TR("common.close");
	drawText(10.0f, 240.0f - 25.0f, 0.5f, 0.4f, 0.4f, ScreenManager::colorTextMuted(), hints);
}

} // namespace UI
