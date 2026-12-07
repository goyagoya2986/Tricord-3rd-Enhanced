#include "discord/expression_parse.h"
#include "utils/json_utils.h"
#include <rapidjson/document.h>

namespace Discord {

namespace {

Sticker parseSticker(const rapidjson::Value &obj) {
	Sticker sticker;
	sticker.id = Utils::Json::getString(obj, "id");
	sticker.name = Utils::Json::getString(obj, "name");
	sticker.format_type = Utils::Json::getInt(obj, "format_type", 1);
	return sticker;
}

void parseStickerArray(const rapidjson::Value &array, std::vector<Sticker> &out) {
	for (rapidjson::SizeType i = 0; i < array.Size(); i++) {
		if (!array[i].IsObject()) {
			continue;
		}
		Sticker sticker = parseSticker(array[i]);
		if (!sticker.id.empty()) {
			out.push_back(std::move(sticker));
		}
	}
}

} // namespace

bool parseEmojiList(const std::string &json, std::vector<Emoji> &out) {
	rapidjson::Document doc;
	if (doc.Parse(json.c_str()).HasParseError() || !doc.IsArray()) {
		return false;
	}
	for (rapidjson::SizeType i = 0; i < doc.Size(); i++) {
		if (!doc[i].IsObject()) {
			continue;
		}
		Emoji emoji;
		emoji.id = Utils::Json::getString(doc[i], "id");
		emoji.name = Utils::Json::getString(doc[i], "name");
		emoji.animated = Utils::Json::getBool(doc[i], "animated");
		// An emoji can be switched off, for instance when the server lost the boost level it needs.
		const bool available = !doc[i].HasMember("available") || Utils::Json::getBool(doc[i], "available");
		if (!emoji.id.empty() && !emoji.name.empty() && available) {
			out.push_back(std::move(emoji));
		}
	}
	return true;
}

bool parseStickerList(const std::string &json, std::vector<Sticker> &out) {
	rapidjson::Document doc;
	if (doc.Parse(json.c_str()).HasParseError() || !doc.IsArray()) {
		return false;
	}
	parseStickerArray(doc, out);
	return true;
}

bool parseStickerPacks(const std::string &json, std::vector<StickerPack> &out) {
	rapidjson::Document doc;
	if (doc.Parse(json.c_str()).HasParseError() || !doc.IsObject() || !doc.HasMember("sticker_packs") ||
	    !doc["sticker_packs"].IsArray()) {
		return false;
	}
	const rapidjson::Value &list = doc["sticker_packs"];
	for (rapidjson::SizeType i = 0; i < list.Size(); i++) {
		if (!list[i].IsObject()) {
			continue;
		}
		StickerPack pack;
		pack.id = Utils::Json::getString(list[i], "id");
		pack.name = Utils::Json::getString(list[i], "name");
		if (list[i].HasMember("stickers") && list[i]["stickers"].IsArray()) {
			parseStickerArray(list[i]["stickers"], pack.stickers);
		}
		if (!pack.stickers.empty()) {
			out.push_back(std::move(pack));
		}
	}
	return true;
}

} // namespace Discord
