#include "ObjectIDs.hpp"
#include "VTGameClient.hpp"

#include "can_arguments_parser.hpp"
#include "console_logger.cpp"
#include "create_can_driver.hpp"
#include "isobus/hardware_integration/can_hardware_interface.hpp"
#include "isobus/isobus/can_network_manager.hpp"
#include "isobus/utility/iop_file_interface.hpp"

#include <algorithm>
#include <chrono>
#include <csignal>
#include <iostream>
#include <string>
#include <thread>

static std::atomic_bool running{ true };

static void signal_handler(int)
{
	running = false;
}

static bool has_argument(int argc, char **argv, const std::string &name)
{
	return std::find(argv + 1, argv + argc, name) != (argv + argc);
}

int main(int argc, char **argv)
{
	std::signal(SIGINT, signal_handler);

	auto pool = isobus::IOPFileInterface::read_iop_file("wolf.iop");
	if (pool.empty())
	{
		std::cerr << "wolf.iop is missing from the working directory" << std::endl;
		return 1;
	}

	auto canParameters = CanParametersParser(argc, argv).parameters();
	if (canParameters.driver.empty())
	{
		canParameters.driver = "proemion";
	}
	if (canParameters.interface.empty() && ("proemion" == canParameters.driver))
	{
		canParameters.interface = "localhost:30006";
	}
	const auto canDriver = CANDriverFactory::create(canParameters.interface, canParameters.driver);
	if (nullptr == canDriver)
	{
		std::cerr << "This build has no CAN driver named " << canParameters.driver << std::endl;
		return 2;
	}

	isobus::CANStackLogger::set_can_stack_logger_sink(&logger);
	isobus::CANStackLogger::set_log_level(isobus::CANStackLogger::LoggingLevel::Info);
	isobus::CANHardwareInterface::set_number_of_can_channels(1);
	isobus::CANHardwareInterface::assign_can_channel_frame_handler(0, canDriver);
	if (!isobus::CANHardwareInterface::start() || !canDriver->get_is_valid())
	{
		std::cerr << "Failed to open " << canParameters.driver << " " << canParameters.interface << std::endl;
		return 3;
	}

	isobus::NAME name(0);
	name.set_arbitrary_address_capable(true);
	name.set_industry_group(2);
	name.set_function_code(static_cast<std::uint8_t>(isobus::NAME::Function::NonVirtualTerminalDisplay));
	name.set_identity_number(1992);
	name.set_manufacturer_code(1407);

	const isobus::NAMEFilter isVT(isobus::NAME::NAMEParameters::FunctionCode, static_cast<std::uint8_t>(isobus::NAME::Function::VirtualTerminal));
	auto internalECU = isobus::CANNetworkManager::CANNetwork.create_internal_control_function(name, 0);
	auto partnerVT = isobus::CANNetworkManager::CANNetwork.create_partnered_control_function(0, { isVT });

	auto vt = std::make_shared<isobus::VirtualTerminalClient>(partnerVT, internalECU);
	const auto version = isobus::IOPFileInterface::hash_object_pool_to_version(pool);
	if (has_argument(argc, argv, "--vector"))
	{
		// The client doesn't upload a pool given like this: https://github.com/Open-Agriculture/AgIsoStack-plus-plus/issues/1093
		vt->set_object_pool(0, &pool, version);
	}
	else
	{
		vt->set_object_pool(0, pool.data(), static_cast<std::uint32_t>(pool.size()), version);
	}
	vt->set_object_pool_scaling(0, DATA_MASK_SIZE, SOFT_KEY_SIZE);
	vt->set_auxiliary_functions_enabled(true);
	VTGameClient gameClient(vt, partnerVT);
	vt->initialize(true);

	auto lastUpdate = std::chrono::steady_clock::now();
	while (running)
	{
		std::this_thread::sleep_for(std::chrono::milliseconds(20));
		const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - lastUpdate);
		lastUpdate += elapsed;
		gameClient.update(static_cast<std::uint32_t>(elapsed.count()));
	}

	vt->terminate();
	isobus::CANHardwareInterface::stop();
	return 0;
}
