#include "GameLogger.hpp"

#include <chrono>
#include <cstdio>
#include <ctime>
#include <iostream>

GameLogger::GameLogger() :
  file(LOG_FILE)
{
}

void GameLogger::sink_CAN_stack_log(LoggingLevel level, const std::string &text)
{
	static constexpr const char *LEVELS[] = { "Debug", "Info", "Warn", "Error", "Critical" };
	const std::lock_guard<std::mutex> lock(mutex);

	const auto now = std::chrono::system_clock::now();
	const std::time_t seconds = std::chrono::system_clock::to_time_t(now);
	const int milliseconds = static_cast<int>(std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count() % 1000);
	char time[16] = {};
	char start[40] = {};
	std::strftime(time, sizeof(time), "%H:%M:%S", std::localtime(&seconds));
	std::snprintf(start, sizeof(start), "%s.%03d [%s]", time, milliseconds, LEVELS[static_cast<int>(level)]);

	std::cout << start << text << std::endl;
	file << start << text << std::endl;
}
