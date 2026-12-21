#pragma once

#include "isobus/isobus/can_stack_logger.hpp"

#include <fstream>
#include <mutex>
#include <string>

/// @brief Writes the log of the game and the CAN stack to the terminal, or the window, and to a file
class GameLogger : public isobus::CANStackLogger
{
public:
	GameLogger();

	void sink_CAN_stack_log(LoggingLevel level, const std::string &text) override;

private:
	static constexpr const char *LOG_FILE = "log.txt"; ///< Starts again with every start of the game

	std::mutex mutex;
	std::ofstream file;
};
