#ifndef FILE_PICKER_SCREEN_H
#define FILE_PICKER_SCREEN_H

#include "ui/screen_manager.h"
#include <string>
#include <vector>

namespace UI {

// Browses the SD card for an image to send. The chosen path is left in a slot that the
// screen which opened the picker collects with takeSelection() when it is shown again.
class FilePickerScreen : public Screen {
  public:
	FilePickerScreen() = default;
	~FilePickerScreen() override = default;

	// Returns true and moves the chosen path into `path` if an image was picked.
	static bool takeSelection(std::string &path);

	void onEnter() override;
	void update() override;
	void renderTop(C3D_RenderTarget *target) override;
	void renderBottom(C3D_RenderTarget *target) override;

  private:
	struct Entry {
		std::string name;
		bool isDir;
	};

	static constexpr size_t MAX_ENTRIES = 1000;
	static constexpr int VISIBLE_ROWS = 6;

	static std::string selectedPath;

	std::vector<Entry> entries;
	std::string currentDir = "sdmc:/";
	int selectedIndex = 0;
	int firstVisible = 0;
	int repeatTimer = 0;
	bool truncated = false;

	bool loadDirectory(const std::string &dir);
	bool atRoot() const;
	void goUp();
	void moveSelection(int step);
	void activate();
};

} // namespace UI

#endif // FILE_PICKER_SCREEN_H
