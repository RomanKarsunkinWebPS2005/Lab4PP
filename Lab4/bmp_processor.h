#pragma once

#define NOMINMAX
#include <windows.h>
#include <mmsystem.h>
#include <cstdint>
#include <vector>
#include <string>

#pragma comment(lib, "winmm.lib")

#pragma pack(push, 1)
struct BMPHeader {
	uint16_t signature;      // "BM"
	uint32_t fileSize;       // Размер файла
	uint16_t reserved1;      // Зарезервировано
	uint16_t reserved2;      // Зарезервировано
	uint32_t dataOffset;     // Смещение до данных изображения
};

struct BMPInfoHeader {
	uint32_t headerSize;     // Размер заголовка (40)
	int32_t width;           // Ширина изображения
	int32_t height;          // Высота изображения
	uint16_t planes;         // Количество плоскостей (1)
	uint16_t bitsPerPixel;   // Бит на пиксель (24)
	uint32_t compression;    // Сжатие (0 - нет)
	uint32_t imageSize;      // Размер изображения
	int32_t xPixelsPerM;     // Горизонтальное разрешение
	int32_t yPixelsPerM;     // Вертикальное разрешение
	uint32_t colorsUsed;     // Количество цветов
	uint32_t colorsImportant;// Важные цвета
};
#pragma pack(pop)

struct RGB {
	uint8_t b, g, r;
};

class BMPProcessor {
public:
	BMPProcessor();
	~BMPProcessor();

	bool Load(const char* filename);
	bool Save(const char* filename);

	void Blur(int iterations = 1);
	void BlurParallel(int numThreads, int iterations = 1, const std::vector<int>& threadPriorities = {}, const std::string& logFileName = "");

	int GetWidth() const { return width; }
	int GetHeight() const { return height; }

	void SetAffinityMask(DWORD_PTR mask);
	void SetStartTime(DWORD startTime) { this->startTime = startTime; }

private:
	BMPHeader header;
	BMPInfoHeader infoHeader;
	std::vector<RGB> pixels;
	int width;
	int height;
	int rowSize;
	DWORD startTime;

	static DWORD WINAPI BlurThreadProc(LPVOID lpParam);

	struct ThreadData {
		BMPProcessor* processor;
		const std::vector<RGB>* source;
		std::vector<RGB>* dest;
		int startX;
		int endX;
		int width;
		int height;
		int threadNumber;
		std::string logFileName;
		CRITICAL_SECTION* logCriticalSection;
	};
};

