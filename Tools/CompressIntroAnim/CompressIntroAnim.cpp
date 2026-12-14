// Packs the frames of the intro logo loop into the format read by Intro.cpp (and the PSP intro):
// a header of three 32 bit values (frame count, width, height), then every frame with four grey
// levels at two bits per pixel, sixteen pixels per 32 bit word.
//
// usage: CompressIntroAnim <folder with the frames as .tga> <output file>
// The frames are taken in the alphabetical order of their file names.

#include <windows.h>

#include <algorithm>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <stdint.h>
#include <string>
#include <vector>

namespace
{
struct GreyImage
{
    unsigned width;
    unsigned height;
    std::vector<uint8_t> levels;    // 0..3, rows from top to bottom
};

std::vector<uint8_t> readFile(std::string const &path)
{
    std::ifstream file(path.c_str(), std::ios::binary);
    if (!file)
    {
        throw std::runtime_error("cannot open " + path);
    }
    return std::vector<uint8_t>(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
}

unsigned readWord(std::vector<uint8_t> const &data, size_t offset)
{
    return data[offset] | (data[offset + 1] << 8);
}

uint8_t greyLevel(uint8_t blue, uint8_t green, uint8_t red)
{
    unsigned const luminance = (red * 299 + green * 587 + blue * 114) / 1000;
    return static_cast<uint8_t>((luminance * 3 + 127) / 255);
}

  // uncompressed true color and color mapped TGA files
GreyImage readTga(std::string const &path)
{
    std::vector<uint8_t> const data = readFile(path);
    if (data.size() < 18)
    {
        throw std::runtime_error("not a TGA file: " + path);
    }

    unsigned const idLength = data[0];
    unsigned const imageType = data[2];
    unsigned const paletteLength = readWord(data, 5);
    unsigned const paletteBytes = (data[1] != 0) ? data[7] / 8 : 0;
    GreyImage image;
    image.width = readWord(data, 12);
    image.height = readWord(data, 14);
    unsigned const pixelBytes = data[16] / 8;
    bool const topDown = (data[17] & 0x20) != 0;

    bool const colorMapped = imageType == 1 && pixelBytes == 1 && paletteBytes >= 3;
    bool const trueColor = imageType == 2 && pixelBytes >= 3;
    if (!colorMapped && !trueColor)
    {
        throw std::runtime_error("only uncompressed true color or color mapped TGA files are supported: " + path);
    }

    size_t const paletteStart = 18 + idLength;
    size_t const pixelStart = paletteStart + paletteLength * paletteBytes;
    if (data.size() < pixelStart + size_t(image.width) * image.height * pixelBytes)
    {
        throw std::runtime_error("TGA file is truncated: " + path);
    }

    image.levels.resize(image.width * image.height);
    for (unsigned row = 0; row < image.height; ++row)
    {
        unsigned const sourceRow = topDown ? row : image.height - 1 - row;
        for (unsigned column = 0; column < image.width; ++column)
        {
            size_t pixel = pixelStart + (size_t(sourceRow) * image.width + column) * pixelBytes;
            if (colorMapped)
            {
                pixel = paletteStart + data[pixel] * paletteBytes;
            }
            image.levels[row * image.width + column] = greyLevel(data[pixel], data[pixel + 1], data[pixel + 2]);
        }
    }
    return image;
}

  // Intro.cpp unpacks: four bytes per word, each byte holding four pixels from the highest bit pair down
std::vector<uint32_t> pack(GreyImage const &image)
{
    std::vector<uint32_t> words(image.levels.size() / 16, 0);
    for (size_t pixel = 0; pixel < image.levels.size(); ++pixel)
    {
        unsigned const shift = 8 * (pixel % 4) + 6 - 2 * ((pixel % 16) / 4);
        words[pixel / 16] |= uint32_t(image.levels[pixel]) << shift;
    }
    return words;
}

std::vector<std::string> framesIn(std::string const &folder)
{
    std::vector<std::string> paths;
    WIN32_FIND_DATAA found;
    HANDLE const search = FindFirstFileA((folder + "\\*.tga").c_str(), &found);
    if (search == INVALID_HANDLE_VALUE)
    {
        throw std::runtime_error("no .tga frames in " + folder);
    }
    do
    {
        paths.push_back(folder + "\\" + found.cFileName);
    } while (FindNextFileA(search, &found));
    FindClose(search);
    std::sort(paths.begin(), paths.end());
    return paths;
}

void compress(std::string const &folder, std::string const &outputPath)
{
    std::vector<std::string> const paths = framesIn(folder);
    std::vector<GreyImage> frames;
    for (size_t frame = 0; frame < paths.size(); ++frame)
    {
        frames.push_back(readTga(paths[frame]));
        if (frames[frame].width != frames[0].width || frames[frame].height != frames[0].height)
        {
            throw std::runtime_error("all frames must have the same size: " + paths[frame]);
        }
    }
    if ((frames[0].width * frames[0].height) % 16 != 0)
    {
        throw std::runtime_error("the frame size must be a multiple of 16 pixels");
    }

    std::ofstream output(outputPath.c_str(), std::ios::binary);
    uint32_t const header[3] = {uint32_t(frames.size()), frames[0].width, frames[0].height};
    output.write(reinterpret_cast<char const *>(header), sizeof(header));
    for (size_t frame = 0; frame < frames.size(); ++frame)
    {
        std::vector<uint32_t> const words = pack(frames[frame]);
        output.write(reinterpret_cast<char const *>(&words[0]), words.size() * sizeof(uint32_t));
    }
    if (!output)
    {
        throw std::runtime_error("cannot write " + outputPath);
    }
    std::cout << frames.size() << " frames of " << frames[0].width << "x" << frames[0].height << " written to " << outputPath << std::endl;
}
} // namespace

int main(int argumentCount, char *arguments[])
{
    if (argumentCount != 3)
    {
        std::cerr << "usage: CompressIntroAnim <folder with the frames as .tga> <output file>" << std::endl;
        return 2;
    }
    try
    {
        compress(arguments[1], arguments[2]);
    }
    catch (std::exception const &error)
    {
        std::cerr << "CompressIntroAnim: " << error.what() << std::endl;
        return 1;
    }
    return 0;
}
