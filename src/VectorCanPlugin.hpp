#pragma once

#ifdef _WIN32

#include "isobus/hardware_integration/can_hardware_plugin.hpp"
#include "isobus/isobus/can_message_frame.hpp"

#include <atomic>
#include <cstdint>
#include <string>

/// @brief Vector CAN adapters, like the VN1610, through Vector's XL Driver Library
/// @details The library is loaded at runtime, so its SDK is not needed to build
class VectorCanPlugin : public isobus::CANHardwarePlugin
{
public:
#ifdef _WIN64
	static constexpr const char *LIBRARY = "vxlapi64.dll";
#else
	static constexpr const char *LIBRARY = "vxlapi.dll";
#endif

	/// @param[in] channel The number of the channel in Vector's hardware list, from 0
	explicit VectorCanPlugin(int channel);
	~VectorCanPlugin() override;

	std::string get_name() const override;
	bool get_is_valid() const override;
	void open() override;
	void close() override;
	bool read_frame(isobus::CANMessageFrame &canFrame) override;
	bool write_frame(const isobus::CANMessageFrame &canFrame) override;

private:
	struct Library;
	struct Event;

	static const Library &get_library();
	bool succeeded(short status, const char *what) const;

	const std::uint64_t channelMask;
	long port = -1;
	void *readEvent = nullptr; ///< Owned by the library
	std::atomic_bool isOpen{ false };
};

#endif
