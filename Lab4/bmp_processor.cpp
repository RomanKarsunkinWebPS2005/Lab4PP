#include "bmp_processor.h"
#include <fstream>
#include <iostream>
#include <algorithm>
#include <cmath>
#include <sstream>

BMPProcessor::BMPProcessor() : width(0), height(0), rowSize(0), startTime(0) {
}

BMPProcessor::~BMPProcessor() {
}

bool BMPProcessor::Load(const char* filename) {
	std::ifstream file(filename, std::ios::binary);
	if (!file.is_open()) {
		std::cerr << "Ошибка: не удалось открыть файл " << filename << std::endl;
		return false;
	}

	file.read(reinterpret_cast<char*>(&header), sizeof(BMPHeader));
	file.read(reinterpret_cast<char*>(&infoHeader), sizeof(BMPInfoHeader));

	if (header.signature != 0x4D42) {
		std::cerr << "Ошибка: неверный формат BMP файла" << std::endl;
		return false;
	}

	if (infoHeader.bitsPerPixel != 24) {
		std::cerr << "Ошибка: поддерживаются только 24-битные BMP файлы" << std::endl;
		return false;
	}

	width = infoHeader.width;
	height = abs(infoHeader.height);

	rowSize = ((width * 3 + 3) / 4) * 4;

	pixels.resize(width * height);

	file.seekg(header.dataOffset, std::ios::beg);

	for (int y = height - 1; y >= 0; y--) {
		file.read(reinterpret_cast<char*>(&pixels[y * width]), width * 3);
		file.seekg(rowSize - width * 3, std::ios::cur);
	}

	file.close();
	return true;
}

bool BMPProcessor::Save(const char* filename) {
	std::ofstream file(filename, std::ios::binary);
	if (!file.is_open()) {
		std::cerr << "Ошибка: не удалось создать файл " << filename << std::endl;
		return false;
	}

	header.dataOffset = sizeof(BMPHeader) + sizeof(BMPInfoHeader);
	header.fileSize = header.dataOffset + rowSize * height;
	infoHeader.imageSize = rowSize * height;

	file.write(reinterpret_cast<char*>(&header), sizeof(BMPHeader));
	file.write(reinterpret_cast<char*>(&infoHeader), sizeof(BMPInfoHeader));

	for (int y = height - 1; y >= 0; y--) {
		file.write(reinterpret_cast<char*>(&pixels[y * width]), width * 3);
		for (int i = width * 3; i < rowSize; i++) {
			file.put(0);
		}
	}

	file.close();
	return true;
}

void BMPProcessor::Blur(int iterations) {
	for (int iter = 0; iter < iterations; iter++) {
		std::vector<RGB> temp = pixels;

		for (int y = 1; y < height - 1; y++) {
			for (int x = 1; x < width - 1; x++) {
				int r = 0, g = 0, b = 0;
				int count = 0;

				for (int dy = -1; dy <= 1; dy++) {
					for (int dx = -1; dx <= 1; dx++) {
						int idx = (y + dy) * width + (x + dx);
						r += temp[idx].r;
						g += temp[idx].g;
						b += temp[idx].b;
						count++;
					}
				}

				int idx = y * width + x;
				pixels[idx].r = r / count;
				pixels[idx].g = g / count;
				pixels[idx].b = b / count;
			}
		}
	}
}

DWORD WINAPI BMPProcessor::BlurThreadProc(LPVOID lpParam) {
	ThreadData* data = static_cast<ThreadData*>(lpParam);

	int actualStartX = std::max(1, data->startX - 1);
	int actualEndX = std::min(data->width - 1, data->endX + 1);

	int pixelNumber = 0;

	for (int y = 1; y < data->height - 1; y++) {
		for (int x = actualStartX; x < actualEndX; x++) {
			DWORD pixelStartTime = timeGetTime();

			int r = 0, g = 0, b = 0;
			int count = 0;

			for (int dy = -1; dy <= 1; dy++) {
				for (int dx = -1; dx <= 1; dx++) {
					int idx = (y + dy) * data->width + (x + dx);
					r += (*data->source)[idx].r;
					g += (*data->source)[idx].g;
					b += (*data->source)[idx].b;
					count++;
				}
			}

			if (x >= data->startX && x < data->endX) {
				int idx = y * data->width + x;
				(*data->dest)[idx].r = r / count;
				(*data->dest)[idx].g = g / count;
				(*data->dest)[idx].b = b / count;

				DWORD pixelEndTime = timeGetTime();
				DWORD pixelTime = pixelEndTime - data->processor->startTime;

				if (!data->logFileName.empty()) {
					EnterCriticalSection(data->logCriticalSection);

					std::ofstream logFile(data->logFileName, std::ios::app);
					if (logFile.is_open()) {
						logFile << data->threadNumber << "|" << pixelNumber << "|" << pixelTime << std::endl;
						logFile.close();
					}

					LeaveCriticalSection(data->logCriticalSection);
				}

				pixelNumber++;
			}
		}
	}

	return 0;
}

void BMPProcessor::BlurParallel(int numThreads, int iterations, const std::vector<int>& threadPriorities, const std::string& logFileName) {
	if (!logFileName.empty()) {
		DeleteFileA(logFileName.c_str());
	}

	CRITICAL_SECTION logCriticalSection;
	InitializeCriticalSection(&logCriticalSection);

	for (int iter = 0; iter < iterations; iter++) {
		std::vector<RGB> source = pixels;

		int stripWidth = width / numThreads;

		std::vector<ThreadData> threadData(numThreads);
		std::vector<HANDLE> handles(numThreads);

		for (int i = 0; i < numThreads; i++) {
			threadData[i].processor = this;
			threadData[i].source = &source;
			threadData[i].dest = &pixels;
			threadData[i].startX = i * stripWidth;
			threadData[i].endX = (i == numThreads - 1) ? width : (i + 1) * stripWidth;
			threadData[i].width = width;
			threadData[i].height = height;
			threadData[i].threadNumber = i + 1;
			threadData[i].logFileName = logFileName;
			threadData[i].logCriticalSection = &logCriticalSection;

			handles[i] = CreateThread(NULL, 0, BlurThreadProc, &threadData[i], CREATE_SUSPENDED, NULL);
			if (handles[i] == NULL) {
				std::cerr << "Ошибка при создании потока " << i << std::endl;
				continue;
			}

			if (i < threadPriorities.size() && threadPriorities[i] != 0) {
				SetThreadPriority(handles[i], threadPriorities[i]);
			}

			ResumeThread(handles[i]);
		}

		WaitForMultipleObjects(numThreads, handles.data(), TRUE, INFINITE);

		for (int i = 0; i < numThreads; i++) {
			if (handles[i] != NULL) {
				CloseHandle(handles[i]);
			}
		}
	}

	DeleteCriticalSection(&logCriticalSection);
}

void BMPProcessor::SetAffinityMask(DWORD_PTR mask) {
	SetProcessAffinityMask(GetCurrentProcess(), mask);
}

