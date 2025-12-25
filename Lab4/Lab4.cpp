#include <windows.h>
#include <mmsystem.h>
#include "bmp_processor.h"
#include <iostream>
#include <iomanip>
#include <string>
#include <vector>
#include <sstream>
#include <algorithm>

#pragma comment(lib, "winmm.lib")

void PrintHelp(const char* programName) {
	std::cout << "Использование: " << programName << " <входной_файл.bmp> <выходной_файл.bmp> [параметры]" << std::endl;
	std::cout << std::endl;
	std::cout << "Параметры:" << std::endl;
	std::cout << "  /threads:<N> или /t:<N>     Количество потоков (обязательно)" << std::endl;
	std::cout << "  /cores:<N> или /c:<N>       Количество ядер (обязательно, 1-4)" << std::endl;
	std::cout << "  /priority:<список> или /p:<список>  Приоритеты потоков через запятую" << std::endl;
	std::cout << "                              Доступные значения: below_normal, normal, above_normal" << std::endl;
	std::cout << "                              Если не указано, все потоки получают normal" << std::endl;
	std::cout << "  /log:<файл>                 Имя файла для записи логов времени обработки" << std::endl;
	std::cout << "                              По умолчанию: thread_times.txt" << std::endl;
	std::cout << "  /?                          Показать эту справку" << std::endl;
	std::cout << std::endl;
	std::cout << "Примеры:" << std::endl;
	std::cout << "  " << programName << " input.bmp output.bmp /t:3 /c:1" << std::endl;
	std::cout << "  " << programName << " input.bmp output.bmp /t:3 /c:1 /p:above_normal,normal,normal" << std::endl;
	std::cout << "  " << programName << " input.bmp output.bmp /t:3 /c:1 /p:above,normal,below" << std::endl;
}

int ParsePriority(const std::string& priorityStr) {
	std::string lower = priorityStr;
	std::transform(lower.begin(), lower.end(), lower.begin(), ::tolower);

	if (lower == "below_normal" || lower == "below") {
		return THREAD_PRIORITY_BELOW_NORMAL;
	}
	else if (lower == "normal" || lower == "norm") {
		return THREAD_PRIORITY_NORMAL;
	}
	else if (lower == "above_normal" || lower == "above") {
		return THREAD_PRIORITY_ABOVE_NORMAL;
	}

	return THREAD_PRIORITY_NORMAL;
}

bool ParseArguments(int argc, char* argv[],
	std::string& inputFile,
	std::string& outputFile,
	int& numThreads,
	int& numCores,
	std::vector<int>& threadPriorities,
	std::string& logFileName) {

	if (argc < 2) {
		return false;
	}

	for (int i = 1; i < argc; i++) {
		std::string arg = argv[i];
		if (arg == "/?" || arg == "-?" || arg == "--help") {
			PrintHelp(argv[0]);
			return false;
		}
	}

	if (argc < 4) {
		std::cerr << "Ошибка: недостаточно аргументов" << std::endl;
		return false;
	}

	inputFile = argv[1];
	outputFile = argv[2];

	numThreads = 0;
	numCores = 0;
	logFileName = "thread_times.txt";

	for (int i = 3; i < argc; i++) {
		std::string arg = argv[i];

		if (arg.find("/threads:") == 0 || arg.find("/t:") == 0) {
			size_t pos = arg.find(":");
			if (pos != std::string::npos) {
				numThreads = std::stoi(arg.substr(pos + 1));
			}
		}
		else if (arg.find("/cores:") == 0 || arg.find("/c:") == 0) {
			size_t pos = arg.find(":");
			if (pos != std::string::npos) {
				numCores = std::stoi(arg.substr(pos + 1));
			}
		}
		else if (arg.find("/priority:") == 0 || arg.find("/p:") == 0) {
			size_t pos = arg.find(":");
			if (pos != std::string::npos) {
				std::string prioritiesStr = arg.substr(pos + 1);
				std::istringstream iss(prioritiesStr);
				std::string priority;
				threadPriorities.clear();

				while (std::getline(iss, priority, ',')) {
					threadPriorities.push_back(ParsePriority(priority));
				}
			}
		}
		else if (arg.find("/log:") == 0) {
			size_t pos = arg.find(":");
			if (pos != std::string::npos) {
				logFileName = arg.substr(pos + 1);
			}
		}
	}
	if (numThreads <= 0) {
		std::cerr << "Ошибка: не указано количество потоков (/threads или /t)" << std::endl;
		return false;
	}

	if (numCores <= 0 || numCores > 4) {
		std::cerr << "Ошибка: не указано количество ядер или значение вне диапазона 1-4 (/cores или /c)" << std::endl;
		return false;
	}

	if (threadPriorities.empty()) {
		threadPriorities.resize(numThreads, THREAD_PRIORITY_NORMAL);
	}
	else if (threadPriorities.size() < numThreads) {
		threadPriorities.resize(numThreads, THREAD_PRIORITY_NORMAL);
	}

	return true;
}

int main(int argc, char* argv[])
{
	SetConsoleOutputCP(1251);
	SetConsoleCP(1251);

	std::string inputFile, outputFile, logFileName;
	int numThreads, numCores;
	std::vector<int> threadPriorities;

	if (!ParseArguments(argc, argv, inputFile, outputFile, numThreads, numCores, threadPriorities, logFileName)) {
		return 1;
	}

	DWORD_PTR affinityMask = 0;
	for (int i = 0; i < numCores; i++) {
		affinityMask |= (1ULL << i);
	}

	timeBeginPeriod(1);

	BMPProcessor processor;

	std::cout << "Загрузка изображения..." << std::endl;
	if (!processor.Load(inputFile.c_str())) {
		timeEndPeriod(1);
		return 1;
	}

	std::cout << "Размер изображения: " << processor.GetWidth()
		<< "x" << processor.GetHeight() << std::endl;

	processor.SetAffinityMask(affinityMask);

	DWORD startTime = timeGetTime();
	processor.SetStartTime(startTime);

	std::cout << "\n=== Параметры обработки ===" << std::endl;
	std::cout << "Количество потоков: " << numThreads << std::endl;
	std::cout << "Количество ядер: " << numCores << std::endl;
	std::cout << "Приоритеты потоков: ";
	for (size_t i = 0; i < threadPriorities.size(); i++) {
		if (i > 0) std::cout << ", ";
		if (threadPriorities[i] == THREAD_PRIORITY_BELOW_NORMAL) {
			std::cout << "below_normal";
		}
		else if (threadPriorities[i] == THREAD_PRIORITY_NORMAL) {
			std::cout << "normal";
		}
		else if (threadPriorities[i] == THREAD_PRIORITY_ABOVE_NORMAL) {
			std::cout << "above_normal";
		}
	}
	std::cout << std::endl;
	std::cout << "Файл логов: " << logFileName << std::endl;
	std::cout << std::endl;

	std::cout << "Обработка изображения..." << std::endl;
	processor.BlurParallel(numThreads, 1, threadPriorities, logFileName);

	std::cout << "Сохранение изображения..." << std::endl;
	if (!processor.Save(outputFile.c_str())) {
		timeEndPeriod(1);
		return 1;
	}

	DWORD endTime = timeGetTime();
	double totalTimeMs = (double)(endTime - startTime);

	timeEndPeriod(1);

	std::cout << std::fixed << std::setprecision(2);
	std::cout << "\n=== Результаты ===" << std::endl;
	std::cout << "Общее время выполнения: " << totalTimeMs << " мс" << std::endl;
	std::cout << "Данные о времени обработки пикселей записаны в файл: " << logFileName << std::endl;
	std::cout << "\nФормат данных в файле: номер_потока|порядковый_номер_пикселя|время_в_мс" << std::endl;

	return 0;
}

