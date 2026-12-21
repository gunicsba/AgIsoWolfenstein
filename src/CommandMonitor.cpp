#include "CommandMonitor.hpp"

#include "isobus/hardware_integration/can_hardware_interface.hpp"
#include "isobus/isobus/can_stack_logger.hpp"
#include "isobus/utility/system_timing.hpp"

#include <cstdio>
#include <string>

CommandMonitor::CommandMonitor()
{
	isobus::CANHardwareInterface::get_can_frame_transmitted_event_dispatcher().add_listener([this](const isobus::CANMessageFrame &frame) { on_transmitted(frame); });
	isobus::CANHardwareInterface::get_can_frame_received_event_dispatcher().add_listener([this](const isobus::CANMessageFrame &frame) { on_received(frame); });
}

void CommandMonitor::on_transmitted(const isobus::CANMessageFrame &frame)
{
	constexpr std::uint32_t ECU_TO_VT = 0xE7;

	if (is_command(frame, ECU_TO_VT))
	{
		const std::lock_guard<std::mutex> lock(mutex);
		if (0 != function)
		{
			report("no answer", isobus::SystemTiming::get_timestamp_ms() - sentTime_ms);
		}
		function = frame.data[0];
		objectID = static_cast<std::uint16_t>(frame.data[1] | (frame.data[2] << 8));
		ownAddress = static_cast<std::uint8_t>(frame.identifier & 0xFF);
		sentTime_ms = isobus::SystemTiming::get_timestamp_ms();
	}
}

void CommandMonitor::on_received(const isobus::CANMessageFrame &frame)
{
	constexpr std::uint32_t VT_TO_ECU = 0xE6;

	if (is_command(frame, VT_TO_ECU))
	{
		const std::lock_guard<std::mutex> lock(mutex);
		if ((frame.data[0] == function) && (((frame.identifier >> 8) & 0xFF) == ownAddress))
		{
			const std::uint32_t time_ms = isobus::SystemTiming::get_timestamp_ms() - sentTime_ms;
			const std::uint8_t error = get_error(frame);

			if (time_ms >= SLOW_TIME_MS)
			{
				report("a slow answer", time_ms);
			}
			if (0 != error)
			{
				report(("error " + std::to_string(static_cast<int>(error))).c_str(), time_ms);
			}
			add_to_summary(time_ms);
			function = 0;
		}
	}
}

bool CommandMonitor::is_command(const isobus::CANMessageFrame &frame, std::uint32_t parameterGroup)
{
	// All the commands with an answer that the game uses are in this range
	return frame.isExtendedFrame && (8 == frame.dataLength) &&
	  (parameterGroup == ((frame.identifier >> 16) & 0xFF)) &&
	  (frame.data[0] >= 0xA0) && (frame.data[0] < 0xC0);
}

std::uint8_t CommandMonitor::get_error(const isobus::CANMessageFrame &answer)
{
	switch (answer.data[0])
	{
		case 0xA0: // Hide/Show
		case 0xA7: // Change Background Colour
			return answer.data[4];
		case 0xA3: // Control Audio Signal
			return answer.data[1];
		case 0xA8: // Change Numeric Value
			return answer.data[3];
		case 0xAE: // Change Soft Key Mask
			return answer.data[5];
		default:
			return 0;
	}
}

void CommandMonitor::add_to_summary(std::uint32_t time_ms)
{
	const std::uint32_t now_ms = isobus::SystemTiming::get_timestamp_ms();

	answers++;
	totalTime_ms += time_ms;
	longestTime_ms = (time_ms > longestTime_ms) ? time_ms : longestTime_ms;
	if ((now_ms - summaryTime_ms) >= SUMMARY_TIME_MS)
	{
		LOG_INFO("[Game]: The VT answered " + std::to_string(answers) + " commands, on average in " + std::to_string(totalTime_ms / answers) + " ms, at most in " + std::to_string(longestTime_ms) + " ms");
		summaryTime_ms = now_ms;
		answers = totalTime_ms = longestTime_ms = 0;
	}
}

void CommandMonitor::report(const char *problem, std::uint32_t time_ms) const
{
	char text[112];
	std::snprintf(text, sizeof(text), "[Game]: The VT gave %s to command 0x%02X, first bytes as object %u, after %u ms", problem, function, objectID, time_ms);
	LOG_WARNING(std::string(text));
}
