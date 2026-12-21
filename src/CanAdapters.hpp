#pragma once

#include "isobus/hardware_integration/can_hardware_plugin.hpp"

#include <memory>
#include <string>

/// @brief The CAN adapters this build can use
class CanAdapters
{
public:
	/// @returns The adapter, or nullptr after telling the user why there is none
	static std::shared_ptr<isobus::CANHardwarePlugin> create(const std::string &name, const std::string &interfaceName);

	static void print();

private:
	struct Adapter
	{
		const char *driver;
		const char *description;
		const char *library; ///< The DLL that has to be installed, if any
	};

	static const Adapter ADAPTERS[];

	static std::shared_ptr<isobus::CANHardwarePlugin> create_plugin(const std::string &driver, const std::string &interfaceName);
	static bool is_library_missing(const char *library);
};
