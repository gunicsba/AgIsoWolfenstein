#pragma once

#include "isobus/hardware_integration/can_hardware_plugin.hpp"

#include <memory>
#include <string>
#include <vector>

/// @brief The CAN adapters this build can use
class CanAdapters
{
public:
	struct Adapter
	{
		const char *driver;
		const char *name;
		const char *help; ///< How to give the interface
		const char *defaultInterface;
		const char *library; ///< The DLL that has to be installed, if any
	};

	static const std::vector<Adapter> &get_all();
	static const char *get_default_interface(const std::string &driver);
	static bool is_library_missing(const char *library);

	/// @returns The adapter, or nullptr after telling the user why there is none
	static std::shared_ptr<isobus::CANHardwarePlugin> create(const std::string &name, const std::string &interfaceName);

	static void print();

private:
	static std::shared_ptr<isobus::CANHardwarePlugin> create_plugin(const std::string &driver, const std::string &interfaceName);
};
