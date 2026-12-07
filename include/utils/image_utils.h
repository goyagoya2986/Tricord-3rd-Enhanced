#pragma once
#include <citro3d.h>
#include <cstdio>

namespace Utils {
namespace Image {

struct TiledData {
	u32 *pixels = nullptr;
	int w = 0, h = 0;
	int p2w = 0, p2h = 0;
	size_t vramSize = 0;
	GPU_TEXCOLOR format = GPU_RGBA8;
};

int maxRemoteDim();
int maxAnimatedDim();
size_t maxAnimatedBytes();

TiledData decodeToTiled(const unsigned char *data, size_t size, int maxWidth = maxRemoteDim(),
                        int maxHeight = maxRemoteDim(), bool noResize = false, float cornerRatio = 0.0f);

// Decodes a small preview (at most maxDim on its longer side) of an image file. A big picture is not decoded
// whole, since that could use more memory than the 3DS has: a JPEG's built-in thumbnail is used instead.
// pixels is null in the result if no preview could be made.
TiledData decodePreview(const unsigned char *data, size_t size, int maxDim);

C3D_Tex *createTexture(const TiledData &tiled);

C3D_Tex *loadTextureFromMemory(const unsigned char *data, size_t size, int &outW, int &outH, bool noResize = false);

C3D_Tex *loadTextureFromMemory(const unsigned char *data, size_t size);

} // namespace Image
} // namespace Utils
