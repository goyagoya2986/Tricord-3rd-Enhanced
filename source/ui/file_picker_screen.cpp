#include "ui/file_picker_screen.h"
#include "core/config.h"
#include "core/i18n.h"
#include "utils/file_utils.h"
#include <algorithm>
#include <citro2d.h>
#include <dirent.h>
#include <sys/stat.h>

namespace UI {

namespace {

constexpr const char *ROOT_DIR = "sdmc:/";

constexpr int REPEAT_FIRST_FRAMES = 20;
constexpr int REPEAT_NEXT_FRAMES = 4;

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
		found.push_back({name, directory});
	}
	closedir(handle);

	std::sort(found.begin(), found.end(), [](const Entry &a, const Entry &b) {
		if (a.isDir != b.isDir) {
			return a.isDir;
		}
		return lowered(a.name) < lowered(b.name);
	});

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
		drawText(x + 15.0f, y + 7.0f, 0.6f, 0.45f, 0.45f, selected ? theme.text : theme.text_muted, label);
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

	std::string help = "\uE000: " + TR("picker.help.select") + "  \uE001: " + TR("picker.help.up") +
	                   "  \uE002: " + TR("picker.help.back");
	drawText(10.0f, 240.0f - 25.0f, 0.5f, 0.4f, 0.4f, theme.text_muted, help);
}

} // namespace UI
