#ifndef EXPRESSION_PARSE_H
#define EXPRESSION_PARSE_H

#include "discord/types.h"
#include <string>
#include <vector>

namespace Discord {

// Readers for Discord's replies about emoji and stickers. Each returns false if the reply is not the
// expected JSON, and otherwise fills `out` (an item without an id is skipped).

// GET /guilds/{id}/emojis. Emoji that are switched off ("available": false) are left out.
bool parseEmojiList(const std::string &json, std::vector<Emoji> &out);
// GET /guilds/{id}/stickers.
bool parseStickerList(const std::string &json, std::vector<Sticker> &out);
// GET /sticker-packs. Packs without stickers are left out.
bool parseStickerPacks(const std::string &json, std::vector<StickerPack> &out);

} // namespace Discord

#endif // EXPRESSION_PARSE_H
