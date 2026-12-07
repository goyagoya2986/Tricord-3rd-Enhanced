#ifndef FILE_PICKER_SCREEN_H
#define FILE_PICKER_SCREEN_H

#include "ui/screen_manager.h"
#include "utils/image_utils.h"
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace UI {

// Browses the SD card for an image or video to send, with a preview of the images. The chosen path is
// left in a slot that the screen which opened the picker collects with takeSelection().
class FilePickerScreen : public Screen {
  public:
	FilePickerScreen();
	~FilePickerScreen() override;

	// Returns true and moves the chosen path into `path` if a file was picked.
	static bool takeSelection(std::string &path);

	void onEnter() override;
	void update() override;
	void renderTop(C3D_RenderTarget *target) override;
	void renderBottom(C3D_RenderTarget *target) override;

  private:
	struct Entry {
		std::string name;
		bool isDir;
		bool isImage;
	};

	// A small preview of one image file. It is decoded on a background thread and turned into a texture here.
	struct Thumb {
		enum class State { LOADING, READY, FAILED };
		State state = State::LOADING;
		C3D_Tex *tex = nullptr;
		int w = 0;
		int h = 0;
	};

	// Shared with the decoding jobs, which can outlive this screen.
	struct Shared {
		struct Finished {
			std::string path;
			Utils::Image::TiledData tiled;
		};
		std::mutex mutex;
		std::vector<Finished> finished;
		bool closed = false;
	};

	static constexpr size_t MAX_ENTRIES = 1000;
	static constexpr int VISIBLE_ROWS = 6;
	static constexpr int PREVIEW_SIZE = 128;
	static constexpr int MAX_LOADING = 2;

	static std::string selectedPath;

	std::vector<Entry> entries;
	std::string currentDir = "sdmc:/";
	int selectedIndex = 0;
	int firstVisible = 0;
	int repeatTimer = 0;
	bool truncated = false;

	std::map<std::string, Thumb> thumbs;
	std::shared_ptr<Shared> shared = std::make_shared<Shared>();

	bool loadDirectory(const std::string &dir);
	bool atRoot() const;
	void goUp();
	void moveSelection(int step);
	void activate();

	void requestThumbs();
	void collectThumbs();
	void releaseThumbs();
	const Thumb *thumbFor(int index) const;
	void drawThumb(const Thumb &thumb, float x, float y, float boxW, float boxH);
};

} // namespace UI

#endif // FILE_PICKER_SCREEN_H
