#include "ui/file_picker_screen.h"
#include "core/config.h"
#include "core/i18n.h"
#include "ui/image_manager.h"
#include "utils/file_utils.h"
#include <algorithm>
#include <cstdlib>
#include <citro2d.h>
#include <dirent.h>
#include <sys/stat.h>

namespace UI {

namespace {

constexpr const char *ROOT_DIR = "sdmc:/";

constexpr int REPEAT_FIRST_FRAMES = 20;
constexpr int REPEAT_NEXT_FRAMES = 4;
// A photo bigger than this is not previewed.
constexpr long MAX_PREVIEW_FILE_BYTES = 12 * 1024 * 1024;

std::string readWholeFile(const std::string &path, long maxBytes) {
	std::string data;
	FILE *f = fopen(path.c_str(), "rb");
	if (!f) {
		return data;
	}
	fseek(f, 0, SEEK_END);
	const long size = ftell(f);
	fseek(f, 0, SEEK_SET);
	if (size > 0 && size <= maxBytes) {
		data.resize((size_t)size);
		if (fread(&data[0], 1, (size_t)size, f) != (size_t)size) {
			data.clear();
		}
	}
	fclose(f);
	return data;
}

bool isDirectory(const std::string &dir, const struct dirent *item) {
	if (item->d_type == DT_DIR) {
		return true;
	}
	if (item->d_type != DT_UNKNOWN) {
		return false;
	}
	struct stat info;
	return stat((dir + item->d_name).c_str(), &info) == 0 && S_ISDIR(info.st_mode);
}

std::string lowered(std::string text) {
	for (char &c : text) {
		c = (char)tolower((unsigned char)c);
	}
	return text;
}

} // namespace

std::string FilePickerScreen::selectedPath;

FilePickerScreen::FilePickerScreen() = default;

FilePickerScreen::~FilePickerScreen() {
	releaseThumbs();
	// Tell any job still running that nobody is waiting for its result.
	std::lock_guard<std::mutex> lock(shared->mutex);
	shared->closed = true;
	for (auto &item : shared->finished) {
		free(item.tiled.pixels);
	}
	shared->finished.clear();
}

void FilePickerScreen::releaseThumbs() {
	for (auto &item : thumbs) {
		if (item.second.tex) {
			C3D_TexDelete(item.second.tex);
			free(item.second.tex);
		}
	}
	thumbs.clear();
}

const FilePickerScreen::Thumb *FilePickerScreen::thumbFor(int index) const {
	if (index < 0 || index >= (int)entries.size() || !entries[index].isImage) {
		return nullptr;
	}
	auto it = thumbs.find(currentDir + entries[index].name);
	return it == thumbs.end() ? nullptr : &it->second;
}

// Starts decoding previews for the rows on screen, the selected one first. Only a couple run at once,
// because each holds the whole file in memory while it works.
void FilePickerScreen::requestThumbs() {
	int loading = 0;
	for (const auto &item : thumbs) {
		if (item.second.state == Thumb::State::LOADING) {
			loading++;
		}
	}

	std::vector<int> wanted;
	if (selectedIndex >= 0 && selectedIndex < (int)entries.size()) {
		wanted.push_back(selectedIndex);
	}
	const int last = std::min((int)entries.size(), firstVisible + VISIBLE_ROWS);
	for (int i = firstVisible; i < last; i++) {
		if (i != selectedIndex) {
			wanted.push_back(i);
		}
	}

	for (int index : wanted) {
		if (loading >= MAX_LOADING) {
			return;
		}
		if (!entries[index].isImage) {
			continue;
		}
		const std::string path = currentDir + entries[index].name;
		if (thumbs.count(path)) {
			continue;
		}
		thumbs[path] = Thumb{};
		loading++;

		auto state = shared;
		ImageManager::getInstance().runOnDecoder([state, path]() {
			Shared::Finished result;
			result.path = path;
			const std::string data = readWholeFile(path, MAX_PREVIEW_FILE_BYTES);
			if (!data.empty()) {
				result.tiled = Utils::Image::decodePreview(reinterpret_cast<const unsigned char *>(data.data()),
				                                           data.size(), PREVIEW_SIZE);
			}
			std::lock_guard<std::mutex> lock(state->mutex);
			if (state->closed) {
				free(result.tiled.pixels);
			} else {
				state->finished.push_back(std::move(result));
			}
		});
	}
}

// Turns finished previews into textures. This runs on the main thread, which owns the GPU.
void FilePickerScreen::collectThumbs() {
	std::vector<Shared::Finished> done;
	{
		std::lock_guard<std::mutex> lock(shared->mutex);
		done.swap(shared->finished);
	}
	for (auto &item : done) {
		auto it = thumbs.find(item.path);
		if (it == thumbs.end()) {
			free(item.tiled.pixels); // the folder was left while this was decoding
			continue;
		}
		Thumb &thumb = it->second;
		if (item.tiled.pixels) {
			thumb.tex = Utils::Image::createTexture(item.tiled);
			thumb.w = item.tiled.w;
			thumb.h = item.tiled.h;
			free(item.tiled.pixels);
		}
		thumb.state = thumb.tex ? Thumb::State::READY : Thumb::State::FAILED;
	}
}

void FilePickerScreen::drawThumb(const Thumb &thumb, float x, float y, float boxW, float boxH) {
	if (!thumb.tex || thumb.w <= 0 || thumb.h <= 0) {
		return;
	}
	const float scale = std::min(boxW / thumb.w, boxH / thumb.h);
	const float drawW = thumb.w * scale;
	const float drawH = thumb.h * scale;
	const float u = (float)thumb.w / thumb.tex->width;
	const float v = (float)thumb.h / thumb.tex->height;
	Tex3DS_SubTexture subtex = {(u16)thumb.w, (u16)thumb.h, 0.0f, 1.0f, u, 1.0f - v};
	const C2D_Image image = {thumb.tex, &subtex};
	C2D_DrawImageAt(image, x + (boxW - drawW) / 2.0f, y + (boxH - drawH) / 2.0f, 0.6f, nullptr, scale, scale);
}

bool FilePickerScreen::takeSelection(std::string &path) {
	if (selectedPath.empty()) {
		return false;
	}
	path = std::move(selectedPath);
	selectedPath.clear();
	return true;
}

void FilePickerScreen::onEnter() {
	selectedPath.clear();
	// Always begin at the top of the SD card, so every folder is reachable from the first screen.
	loadDirectory(ROOT_DIR);
}

bool FilePickerScreen::loadDirectory(const std::string &dir) {
	DIR *handle = opendir(dir.c_str());
	if (!handle) {
		return false;
	}

	std::vector<Entry> found;
	truncated = false;
	while (const struct dirent *item = readdir(handle)) {
		const std::string name = item->d_name;
		if (name.empty() || name[0] == '.') {
			continue;
		}
		const bool directory = isDirectory(dir, item);
		if (!directory && Utils::File::uploadMimeType(name).empty()) {
			continue;
		}
		if (found.size() >= MAX_ENTRIES) {
			truncated = true;
			break;
		}
		found.push_back({name, directory, !directory && !Utils::File::imageMimeType(name).empty()});
	}
	closedir(handle);

	std::sort(found.begin(), found.end(), [](const Entry &a, const Entry &b) {
		if (a.isDir != b.isDir) {
			return a.isDir;
		}
		return lowered(a.name) < lowered(b.name);
	});

	releaseThumbs();
	entries = std::move(found);
	currentDir = dir;
	if (currentDir.back() != '/') {
		currentDir += '/';
	}
	selectedIndex = 0;
	firstVisible = 0;
	return true;
}

bool FilePickerScreen::atRoot() const { return currentDir == ROOT_DIR; }

void FilePickerScreen::goUp() {
	if (atRoot()) {
		return;
	}
	std::string parent = currentDir;
	parent.pop_back();
	const size_t slash = parent.find_last_of('/');
	parent = (slash == std::string::npos) ? ROOT_DIR : parent.substr(0, slash + 1);
	if (parent.size() < std::string(ROOT_DIR).size()) {
		parent = ROOT_DIR;
	}
	loadDirectory(parent);
}

void FilePickerScreen::moveSelection(int step) {
	const int total = (int)entries.size();
	if (total == 0) {
		return;
	}
	selectedIndex = (selectedIndex + step + total) % total;
	if (selectedIndex < firstVisible) {
		firstVisible = selectedIndex;
	} else if (selectedIndex >= firstVisible + VISIBLE_ROWS) {
		firstVisible = selectedIndex - VISIBLE_ROWS + 1;
	}
}

void FilePickerScreen::activate() {
	if (selectedIndex < 0 || selectedIndex >= (int)entries.size()) {
		return;
	}
	const Entry &entry = entries[selectedIndex];
	if (entry.isDir) {
		loadDirectory(currentDir + entry.name + "/");
		return;
	}
	selectedPath = currentDir + entry.name;
	ScreenManager::getInstance().returnToPreviousScreen();
}

void FilePickerScreen::update() {
	const u32 kDown = hidKeysDown();
	const u32 kHeld = hidKeysHeld();

	collectThumbs();
	requestThumbs();

	// B goes up a folder, and closes the picker when there is no folder above.
	if (kDown & KEY_B) {
		if (atRoot()) {
			ScreenManager::getInstance().returnToPreviousScreen();
		} else {
			goUp();
		}
		return;
	}
	// X closes the picker without choosing anything.
	if (kDown & KEY_X) {
		ScreenManager::getInstance().returnToPreviousScreen();
		return;
	}
	if (kDown & KEY_A) {
		activate();
		return;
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

void FilePickerScreen::renderTop(C3D_RenderTarget *target) {
	const auto &theme = Config::getInstance().getTheme();
	C2D_TargetClear(target, theme.bg);
	C2D_SceneBegin(target);

	const float width = 400.0f;
	const float headerH = 26.0f;

	C2D_DrawRectSolid(0, 0, 0.9f, width, headerH, ScreenManager::colorHeaderGlass());
	C2D_DrawRectSolid(0, headerH - 1.0f, 0.91f, width, 1.0f, ScreenManager::colorHeaderBorder());
	drawCenteredText(4.0f, 0.95f, 0.52f, 0.52f, theme.text, TR("picker.title"), width);

	if (entries.empty()) {
		drawCenteredText(110.0f, 0.6f, 0.45f, 0.45f, theme.text_muted, TR("picker.empty"), width);
		return;
	}

	const float x = 10.0f;
	const float rowH = 30.0f;
	float y = headerH + 6.0f;
	const int last = std::min((int)entries.size(), firstVisible + VISIBLE_ROWS);

	for (int i = firstVisible; i < last; i++) {
		const bool selected = (i == selectedIndex);
		drawRoundedRect(x, y, 0.5f, width - 20.0f, rowH, 8.0f, selected ? theme.bg_light : theme.bg_dark);
		if (selected) {
			drawRoundedRect(x, y + 4.0f, 0.55f, 4.0f, rowH - 8.0f, 2.0f, theme.selection);
		}

		// Folders are marked with a trailing slash, as the glyph set has no folder icon.
		std::string label = entries[i].name + (entries[i].isDir ? "/" : "");
		float textX = x + 15.0f;
		if (entries[i].isImage) {
			// A small preview sits beside the name, so a file can be told apart by how it looks.
			textX = x + 48.0f;
			const float box = rowH - 4.0f;
			const Thumb *thumb = thumbFor(i);
			if (thumb && thumb->state == Thumb::State::READY) {
				drawThumb(*thumb, x + 15.0f, y + 2.0f, box, box);
			} else {
				C2D_DrawRectSolid(x + 15.0f, y + 2.0f, 0.55f, box, box, theme.bg);
			}
		}
		drawText(textX, y + 7.0f, 0.6f, 0.45f, 0.45f, selected ? theme.text : theme.text_muted, label);
		y += rowH + 4.0f;
	}
}

void FilePickerScreen::renderBottom(C3D_RenderTarget *target) {
	const auto &theme = Config::getInstance().getTheme();
	C2D_TargetClear(target, theme.bg_dark);
	C2D_SceneBegin(target);

	const float width = 320.0f;

	// Start to the right of the launcher button that ScreenManager draws in the top left corner.
	drawText(44.0f, 10.0f, 0.6f, 0.45f, 0.45f, theme.text_muted, TR("picker.location"));
	C2D_DrawRectSolid(10, 28, 0.5f, width - 20, 1, theme.separator);

	// The path can be long, so show its tail.
	std::string shown = currentDir;
	const size_t maxChars = 44;
	if (shown.size() > maxChars) {
		shown = "..." + shown.substr(shown.size() - (maxChars - 3));
	}
	drawText(10.0f, 36.0f, 0.6f, 0.45f, 0.45f, theme.text, shown);

	if (truncated) {
		drawText(10.0f, 56.0f, 0.6f, 0.4f, 0.4f, theme.error, TR("picker.truncated"));
	}

	// A larger preview of the selected file, between the path and the key help.
	const float boxX = 60.0f;
	const float boxY = 72.0f;
	const float boxW = 200.0f;
	const float boxH = 136.0f;
	if (selectedIndex >= 0 && selectedIndex < (int)entries.size() && !entries[selectedIndex].isDir) {
		drawRoundedRect(boxX, boxY, 0.5f, boxW, boxH, 8.0f, theme.bg);
		const Thumb *thumb = thumbFor(selectedIndex);
		if (!entries[selectedIndex].isImage) {
			drawCenteredText(boxY + boxH / 2.0f - 8.0f, 0.6f, 0.45f, 0.45f, theme.text_muted, TR("picker.video"), 320.0f);
		} else if (!thumb || thumb->state == Thumb::State::LOADING) {
			drawCenteredText(boxY + boxH / 2.0f - 8.0f, 0.6f, 0.45f, 0.45f, theme.text_muted, TR("common.loading"), 320.0f);
		} else if (thumb->state == Thumb::State::FAILED) {
			drawCenteredText(boxY + boxH / 2.0f - 8.0f, 0.6f, 0.45f, 0.45f, theme.text_muted, TR("picker.no_preview"), 320.0f);
		} else {
			drawThumb(*thumb, boxX + 4.0f, boxY + 4.0f, boxW - 8.0f, boxH - 8.0f);
		}
	}

	std::string help = "\uE000: " + TR("picker.help.select") + "  \uE001: " + TR("picker.help.up") +
	                   "  \uE002: " + TR("picker.help.back");
	drawText(10.0f, 240.0f - 25.0f, 0.5f, 0.4f, 0.4f, theme.text_muted, help);
}

} // namespace UI
