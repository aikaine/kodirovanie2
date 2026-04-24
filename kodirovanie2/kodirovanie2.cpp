#include <cstdint>
#include <cstdlib>
#include <cerrno>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <sys/stat.h>
#include <sys/types.h>
#include <vector>
#ifdef _WIN32
#include <direct.h>  // для _mkdir
#else
#include <sys/stat.h>
#include <sys/types.h>
#endif
using namespace std;

#pragma pack(push, 1)
struct BitmapFileHeader {
    uint16_t bfType;
    uint32_t bfSize;
    uint16_t bfReserved1;
    uint16_t bfReserved2;
    uint32_t bfOffBits;
};

struct BitmapInfoHeader {
    uint32_t biSize;
    int32_t biWidth;
    int32_t biHeight;
    uint16_t biPlanes;
    uint16_t biBitCount;
    uint32_t biCompression;
    uint32_t biSizeImage;
    int32_t biXPelsPerMeter;
    int32_t biYPelsPerMeter;
    uint32_t biClrUsed;
    uint32_t biClrImportant;
};
#pragma pack(pop)

struct Pixel {
    uint8_t b = 0;
    uint8_t g = 0;
    uint8_t r = 0;
};

struct BitmapImage {
    BitmapFileHeader fileHeader{};
    BitmapInfoHeader infoHeader{};
    vector<vector<Pixel>> pixels;
};

uint32_t rowStride(int width) {
    return static_cast<uint32_t>((width * 3 + 3) & ~3);
}

BitmapImage readBitmap(const string& path) {
    ifstream input(path, ios::binary);
    if (!input) {
        throw runtime_error("Не удалось открыть файл: " + path);
    }

    BitmapImage image;
    input.read(reinterpret_cast<char*>(&image.fileHeader), sizeof(image.fileHeader));
    input.read(reinterpret_cast<char*>(&image.infoHeader), sizeof(image.infoHeader));

    if (!input) {
        throw runtime_error("Не удалось прочитать заголовки BMP.");
    }

    if (image.fileHeader.bfType != 0x4D42) {
        throw runtime_error("Файл не является BMP.");
    }

    if (image.infoHeader.biSize != 40) {
        throw runtime_error("Поддерживается только BITMAPINFOHEADER размером 40 байт.");
    }

    if (image.infoHeader.biBitCount != 24) {
        throw runtime_error("Поддерживаются только 24-битные BMP изображения.");
    }

    if (image.infoHeader.biCompression != 0) {
        throw runtime_error("Поддерживаются только несжатые BMP (BI_RGB).");
    }

    const int width = image.infoHeader.biWidth;
    const int height = abs(image.infoHeader.biHeight);
    const bool bottomUp = image.infoHeader.biHeight > 0;
    const uint32_t stride = rowStride(width);

    image.pixels.assign(height, vector<Pixel>(width));
    input.seekg(static_cast<streamoff>(image.fileHeader.bfOffBits), ios::beg);

    vector<uint8_t> row(stride);
    for (int rowIndex = 0; rowIndex < height; ++rowIndex) {
        input.read(reinterpret_cast<char*>(row.data()), static_cast<streamsize>(row.size()));
        if (!input) {
            throw runtime_error("Ошибка чтения пиксельных данных.");
        }

        const int targetRow = bottomUp ? (height - 1 - rowIndex) : rowIndex;
        for (int x = 0; x < width; ++x) {
            const size_t offset = static_cast<size_t>(x) * 3;
            image.pixels[targetRow][x] = Pixel{ row[offset], row[offset + 1], row[offset + 2] };
        }
    }

    return image;
}

void printHeaders(const BitmapImage& image) {
    const auto& fh = image.fileHeader;
    const auto& ih = image.infoHeader;

    cout << "ЗАГОЛОВОК BMP ФАЙЛА\n";
    cout << "Тип файла: 0x" << hex << fh.bfType << dec << '\n';
    cout << "Размер файла: " << fh.bfSize << " байт\n";
    cout << "Зарезервировано 1: " << fh.bfReserved1 << '\n';
    cout << "Зарезервировано 2: " << fh.bfReserved2 << '\n';
    cout << "Смещение до пиксельных данных: " << fh.bfOffBits << " байт\n\n";

    cout << "ЗАГОЛОВОК ИНФОРМАЦИИ BMP\n";
    cout << "Размер заголовка: " << ih.biSize << " байт\n";
    cout << "Ширина: " << ih.biWidth << " пикселей\n";
    cout << "Высота: " << ih.biHeight << " пикселей\n";
    cout << "Цветовых плоскостей: " << ih.biPlanes << '\n';
    cout << "Бит на пиксель: " << ih.biBitCount << '\n';
    cout << "Тип сжатия: " << (ih.biCompression == 0 ? "без сжатия" : "сжато") << '\n';
    cout << "Размер пиксельных данных: " << ih.biSizeImage << " байт\n";
    cout << "Разрешение по X: " << ih.biXPelsPerMeter << " пикс/метр\n";
    cout << "Разрешение по Y: " << ih.biYPelsPerMeter << " пикс/метр\n";
    cout << "Использовано цветов: " << ih.biClrUsed << '\n';
    cout << "Важных цветов: " << ih.biClrImportant << "\n\n";
}

void createDirectoryIfNeeded(const string& path) {
#ifdef _WIN32
    if (_mkdir(path.c_str()) != 0 && errno != EEXIST) {
        throw runtime_error("Не удалось создать папку: " + path);
    }
#else
    if (mkdir(path.c_str(), 0755) != 0 && errno != EEXIST) {
        throw runtime_error("Не удалось создать папку: " + path);
    }
#endif
}

void saveBitmap24(const string& path, const vector<vector<Pixel>>& pixels) {
    if (pixels.empty() || pixels.front().empty()) {
        throw runtime_error("Нельзя сохранить пустое изображение.");
    }

    const int height = static_cast<int>(pixels.size());
    const int width = static_cast<int>(pixels.front().size());
    const uint32_t stride = rowStride(width);
    const uint32_t imageSize = stride * static_cast<uint32_t>(height);

    BitmapFileHeader fileHeader{};
    fileHeader.bfType = 0x4D42;
    fileHeader.bfSize = sizeof(BitmapFileHeader) + sizeof(BitmapInfoHeader) + imageSize;
    fileHeader.bfReserved1 = 0;
    fileHeader.bfReserved2 = 0;
    fileHeader.bfOffBits = sizeof(BitmapFileHeader) + sizeof(BitmapInfoHeader);

    BitmapInfoHeader infoHeader{};
    infoHeader.biSize = sizeof(BitmapInfoHeader);
    infoHeader.biWidth = width;
    infoHeader.biHeight = height;
    infoHeader.biPlanes = 1;
    infoHeader.biBitCount = 24;
    infoHeader.biCompression = 0;
    infoHeader.biSizeImage = imageSize;
    infoHeader.biXPelsPerMeter = 3780;
    infoHeader.biYPelsPerMeter = 3780;
    infoHeader.biClrUsed = 0;
    infoHeader.biClrImportant = 0;

    ofstream output(path, ios::binary);
    if (!output) {
        throw runtime_error("Не удалось создать файл: " + path);
    }

    output.write(reinterpret_cast<const char*>(&fileHeader), sizeof(fileHeader));
    output.write(reinterpret_cast<const char*>(&infoHeader), sizeof(infoHeader));

    vector<uint8_t> row(stride, 0);
    for (int y = height - 1; y >= 0; --y) {
        fill(row.begin(), row.end(), 0);
        for (int x = 0; x < width; ++x) {
            const size_t offset = static_cast<size_t>(x) * 3;
            row[offset] = pixels[y][x].b;
            row[offset + 1] = pixels[y][x].g;
            row[offset + 2] = pixels[y][x].r;
        }
        output.write(reinterpret_cast<const char*>(row.data()), static_cast<streamsize>(row.size()));
    }
}

vector<vector<Pixel>> extractChannel(
    const vector<vector<Pixel>>& pixels,
    char channel
) {
    auto result = pixels;
    for (auto& row : result) {
        for (auto& pixel : row) {
            if (channel != 'b') {
                pixel.b = 0;
            }
            if (channel != 'g') {
                pixel.g = 0;
            }
            if (channel != 'r') {
                pixel.r = 0;
            }
        }
    }
    return result;
}

vector<vector<Pixel>> buildBitPlane(
    const vector<vector<Pixel>>& pixels,
    int bitIndex
) {
    const int height = static_cast<int>(pixels.size());
    const int width = static_cast<int>(pixels.front().size());
    vector<vector<Pixel>> plane(height, vector<Pixel>(width));

    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const Pixel& pixel = pixels[y][x];
            const int gray = static_cast<int>(
                0.299f * pixel.r + 0.587f * pixel.g + 0.114f * pixel.b
                );
            const uint8_t value = ((gray >> bitIndex) & 1) ? 255 : 0;
            plane[y][x] = Pixel{ value, value, value };
        }
    }

    return plane;
}

int main(int argc, char* argv[]) {
    setlocale(LC_ALL,"ru");
    try {
        const string inputFile = (argc > 1) ? argv[1] : "tricolor.bmp";
        const BitmapImage image = readBitmap(inputFile);

        printHeaders(image);

        const string outputDir = "output";
        createDirectoryIfNeeded(outputDir);

        saveBitmap24(outputDir + "/blue.bmp", extractChannel(image.pixels, 'b'));
        saveBitmap24(outputDir + "/green.bmp", extractChannel(image.pixels, 'g'));
        saveBitmap24(outputDir + "/red.bmp", extractChannel(image.pixels, 'r'));

        for (int bit = 0; bit < 8; ++bit) {
            saveBitmap24(outputDir + "/bit_plane_" + to_string(bit) + ".bmp", buildBitPlane(image.pixels, bit));
        }

        cout << "Файлы сохранены в папку: " << outputDir << '\n';
    }
    catch (const exception& error) {
        cerr << "Ошибка: " << error.what() << '\n';
        return 1;
    }

    return 0;
}
