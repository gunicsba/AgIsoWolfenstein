#pragma once

#include "isobus/isobus/can_message_frame.hpp"

#include <cstdint>
#include <mutex>

/// @brief Writes into the log which commands the VT doesn't answer, or answers slowly or with an error, and how fast it is
/// @details The CAN stack only tells that a command timed out. The next one waits until then.
class CommandMonitor
{
public:
	/// @brief Starts listening to the CAN hardware, call it before the hardware is started
	CommandMonitor();

private:
	static constexpr std::uint32_t SLOW_TIME_MS = 500;
	static constexpr std::uint32_t SUMMARY_TIME_MS = 10000;

	void on_transmitted(const isobus::CANMessageFrame &frame);
	void on_received(const isobus::CANMessageFrame &frame);
	static bool is_command(const isobus::CANMessageFrame &frame, std::uint32_t parameterGroup);
	void report(const char *problem, std::uint32_t time_ms) const;
	/// @returns The error codes in the answer, 0 if there is none
	static std::uint8_t get_error(const isobus::CANMessageFrame &answer);
	void add_to_summary(std::uint32_t time_ms);

	std::mutex mutex;
	std::uint8_t function = 0; ///< Of the command that waits for its answer, or 0
	std::uint16_t objectID = 0;
	std::uint8_t ownAddress = 0;
	std::uint32_t sentTime_ms = 0;
	std::uint32_t summaryTime_ms = 0; ///< When the summary was started
	std::uint32_t answers = 0;
	std::uint32_t totalTime_ms = 0;
	std::uint32_t longestTime_ms = 0;
};
