#include "CanAdapters.hpp"
#include "CommandMonitor.hpp"
#include "ControlWindow.hpp"
#include "GameLogger.hpp"
#include "ObjectIDs.hpp"
#include "TerminalKeyboard.hpp"
#include "VTGameClient.hpp"

#include "isobus/hardware_integration/can_hardware_interface.hpp"
#include "isobus/isobus/can_network_manager.hpp"
#include "isobus/utility/iop_file_interface.hpp"

#include <algorithm>
#include <chrono>
#include <csignal>
#include <filesystem>
#include <iostream>
#include <string>
#include <thread>

static std::atomic_bool running{ true };

static void signal_handler(int)
{
	running = false;
}

struct Options
{
	std::string driver = "proemion";
	std::string interfaceName;
	bool useVector = false;
	bool stopWithWindow = false; ///< Started by ControlWindow, which isn't for people
	bool showHelp = false;
	bool isValid = true;
};

static Options parse_arguments(int argc, char **argv)
{
	Options options;

	for (int i = 1; i < argc; i++)
	{
		const std::string argument = argv[i];
		const bool hasValue = (i + 1) < argc;

		if (("--help" == argument) || ("-h" == argument))
		{
			options.showHelp = true;
		}
		else if ("--stop-with-window" == argument)
		{
			options.stopWithWindow = true;
		}
		else if ("--vector" == argument)
		{
			options.useVector = true;
		}
		else if ((("--driver" == argument) || ("-d" == argument)) && hasValue)
		{
			options.driver = argv[++i];
		}
		else if ((("--interface" == argument) || ("-i" == argument)) && hasValue)
		{
			options.interfaceName = argv[++i];
		}
		else
		{
			std::cerr << "Unknown or incomplete option: " << argument << "\n\n";
			options.isValid = false;
		}
	}
	if (options.interfaceName.empty())
	{
		options.interfaceName = CanAdapters::get_default_interface(options.driver);
	}
	return options;
}

static void print_help()
{
	std::cout << "AgIsoWolfenstein " GAME_VERSION ", a Wolfenstein-style game on an ISOBUS Virtual Terminal\n\n"
	             "Usage: AgIsoWolfenstein [options]\n"
#ifdef _WIN32
	             "Without options it opens a window to choose the adapter and to start the game.\n"
#else
	             "Play with the arrows or WASD and Space in the terminal, stop with Ctrl+C.\n"
#endif
	             "\n"
	             "  -d, --driver <name>       CAN adapter, proemion if not given\n"
	             "  -i, --interface <which>   Address or number of the adapter, localhost:30006 for proemion if not given\n"
	             "      --vector              Upload the object pool as a std::vector, to test AgIsoStack++ issue 1093\n"
	             "  -h, --help                Show this help\n\n"
	             "CAN adapters:\n";
	CanAdapters::print();
	std::cout << "\nExample: AgIsoWolfenstein --interface 192.168.1.50:30000" << std::endl;
}

static bool is_running(const Options &options)
{
#ifdef _WIN32
	if (options.stopWithWindow && ControlWindow::is_stop_requested())
	{
		return false;
	}
#else
	static_cast<void>(options);
#endif
	return running;
}

static void press_keys(VTGameClient &gameClient, const std::string &keys)
{
	for (const char key : keys)
	{
		const bool isPressed = (key >= 'A') && (key <= 'Z');

		switch (isPressed ? key : (key - 'a' + 'A'))
		{
			case 'W':
				gameClient.press_button(VTGameClient::Button::Forward, isPressed);
				break;
			case 'S':
				gameClient.press_button(VTGameClient::Button::Back, isPressed);
				break;
			case 'A':
				gameClient.press_button(VTGameClient::Button::Left, isPressed);
				break;
			case 'D':
				gameClient.press_button(VTGameClient::Button::Right, isPressed);
				break;
			case 'F':
				gameClient.press_button(VTGameClient::Button::Fire, isPressed);
				break;
			default:
				break;
		}
		if (isPressed)
		{
			LOG_INFO("[Game]: Key " + std::string(1, key));
		}
	}
}

int main(int argc, char **argv)
{
#ifdef _WIN32
	if (1 == argc)
	{
		return ControlWindow().run();
	}
#endif
	const auto options = parse_arguments(argc, argv);
	if (options.showHelp || !options.isValid)
	{
		print_help();
		return options.isValid ? 0 : 1;
	}
	std::signal(SIGINT, signal_handler);
	std::signal(SIGTERM, signal_handler);
#ifndef _WIN32
	std::signal(SIGHUP, signal_handler);
	// The object pool is next to the program. A Mac starts it in the home folder.
	std::error_code error;
	std::filesystem::current_path(std::filesystem::path(argv[0]).parent_path(), error);
#endif

	auto pool = isobus::IOPFileInterface::read_iop_file("wolf.iop");
	if (pool.empty())
	{
		std::cerr << "wolf.iop is missing from the working directory, unpack it next to the program" << std::endl;
		return 1;
	}

	const auto canDriver = CanAdapters::create(options.driver, options.interfaceName);
	if (nullptr == canDriver)
	{
		return 2;
	}

	static GameLogger logger; // The threads of the CAN stack may log until the end
	isobus::CANStackLogger::set_can_stack_logger_sink(&logger);
	isobus::CANStackLogger::set_log_level(isobus::CANStackLogger::LoggingLevel::Info);
	LOG_INFO("[Game]: AgIsoWolfenstein " GAME_VERSION ", " + options.driver + " " + options.interfaceName);
	isobus::CANHardwareInterface::set_number_of_can_channels(1);
	isobus::CANHardwareInterface::assign_can_channel_frame_handler(0, canDriver);
	CommandMonitor commandMonitor;
	if (!isobus::CANHardwareInterface::start() || !canDriver->get_is_valid())
	{
		std::cerr << "Failed to open " << options.driver << " " << options.interfaceName << std::endl;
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
	if (options.useVector)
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

#ifndef _WIN32
	TerminalKeyboard keyboard;
#endif
	auto lastUpdate = std::chrono::steady_clock::now();
	while (is_running(options))
	{
		std::this_thread::sleep_for(std::chrono::milliseconds(20));
		const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - lastUpdate);
		lastUpdate += elapsed;
#ifdef _WIN32
		if (options.stopWithWindow)
		{
			press_keys(gameClient, ControlWindow::read_keys());
		}
#else
		press_keys(gameClient, keyboard.read_keys(static_cast<std::uint32_t>(elapsed.count())));
#endif
		gameClient.update(static_cast<std::uint32_t>(elapsed.count()));
	}

	vt->terminate();
	isobus::CANHardwareInterface::stop();
	return 0;
}
