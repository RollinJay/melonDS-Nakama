#include "GPU_Texreplace.h"
#include "Platform.h"

#include <vector>

// the paths are UTF-8
#define STBIW_WINDOWS_UTF8

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

namespace Texreplace
{

#define CHANNELS_RGBA 4

unsigned char* LoadTextureFromFile(const char* path, int* width, int* height, int* channels)
{
    melonDS::Platform::FileHandle* file = melonDS::Platform::OpenFile(path, melonDS::Platform::FileMode::Read);
    if (file == nullptr) {
        return nullptr;
    }
    std::vector<unsigned char> fileData(melonDS::Platform::FileLength(file));
    melonDS::Platform::FileRead(fileData.data(), fileData.size(), 1, file);
    melonDS::Platform::CloseFile(file);

    unsigned char* imageData = stbi_load_from_memory(fileData.data(), (int)fileData.size(), width, height, channels, CHANNELS_RGBA);
    if (imageData == nullptr) {
        return nullptr;
    }

    *channels = CHANNELS_RGBA; // what stbi_load() has been asked for
    for (int y = 0; y < (*height); ++y) {
        for (int x = 0; x < (*width); ++x) {
            unsigned char* pixel = imageData + (y * (*width) + x) * CHANNELS_RGBA;
            unsigned char r = pixel[0];
            unsigned char g = pixel[1];
            unsigned char b = pixel[2];
            unsigned char alpha = pixel[3];
            r = (r >> 2);
            g = (g >> 2);
            b = (b >> 2);
            alpha = (alpha >> 3);
            pixel[0] = r;
            pixel[1] = g;
            pixel[2] = b;
            pixel[3] = alpha;
        }
    }

    return imageData;
}

void FreeTexture(unsigned char* imageData)
{
    stbi_image_free(imageData);
}

void ExportTextureAsFile(unsigned char* data, const char* path, u32 width, u32 height, u32 channels)
{
    // already exported?
    if (melonDS::Platform::FileExists(path)) return;

    unsigned char* newImageData = (unsigned char*)malloc((height) * (width) * (channels) * sizeof(unsigned char[4]));

    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            unsigned char* pixel = ((unsigned char*)data) + (y * width + x) * (channels);
            unsigned char* newPixel = ((unsigned char*)newImageData) + (y * width + x) * (channels);
            unsigned char r = pixel[0];
            unsigned char g = pixel[1];
            unsigned char b = pixel[2];
            unsigned char alpha = pixel[3];
            r = (r << 2);
            g = (g << 2);
            b = (b << 2);
            alpha = (alpha + 1 << 3) - 1;
            if (alpha <= 0x7) alpha = 0;
            newPixel[0] = r;
            newPixel[1] = g;
            newPixel[2] = b;
            newPixel[3] = alpha;
        }
    }

    stbi_write_png(path, width, height, channels, newImageData, width * channels);
    free(newImageData);
}
}