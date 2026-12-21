#include "CanAdapters.hpp"

#include "VectorCanPlugin.hpp"
#include "isobus/hardware_integration/available_can_drivers.hpp"

#include <iomanip>
#include <iostream>
#include <stdexcept>

#ifdef _WIN32
#include <windows.h>
#endif

const CanAdapters::Adapter CanAdapters::ADAPTERS[] = {
#ifdef ISOBUS_PROEMIONCANLINK_AVAILABLE
	{ "proemion", "Proemion CANlink over TCP, --interface <IP or host>[:<port>]", nullptr },
#endif
#ifdef ISOBUS_WINDOWSPCANBASIC_AVAILABLE
	{ "peak", "PEAK PCAN-USB, also as pcan, --interface 1 for the first one", "PCANBasic.dll" },
#endif
#ifdef ISOBUS_MACCANPCAN_AVAILABLE
	{ "peak", "PEAK PCAN-USB, also as pcan, --interface 1 for the first one", nullptr },
#endif
#ifdef ISOBUS_SOCKETCAN_AVAILABLE
	{ "socketcan", "SocketCAN, --interface can0", nullptr },
#endif
#ifdef ISOBUS_WINDOWSCANDLELIGHT_AVAILABLE
	{ "candle", "candleLight, also as gs_usb, --interface 0 for the first one", nullptr },
#endif
#ifdef _WIN32
	{ "vector", "Vector VN16xx and others, --interface 0 for the first channel", VectorCanPlugin::LIBRARY },
#endif
#ifdef ISOBUS_WINDOWSKVASERCANLIB_AVAILABLE
	{ "kvaser", "Kvaser, --interface 0 for the first channel", "canlib32.dll" },
#endif
#ifdef ISOBUS_CANSUB_AVAILABLE
	{ "cansub", "CSS Electronics CANsub, --interface <host>[@<channel>]", nullptr },
#endif
#ifdef ISOBUS_WINDOWSINNOMAKERUSB2CAN_AVAILABLE
	{ "innomaker", "InnoMaker USB2CAN, --interface 0 for the first one", "InnoMakerUsb2CanLib.dll" },
#endif
#ifdef ISOBUS_TOUCAN_AVAILABLE
	{ "toucan", "Rusoku TouCAN, --interface <serial number>", "canal.dll" },
#endif
#ifdef ISOBUS_SYS_TEC_AVAILABLE
	{ "systec", "SYS TEC USB-CANmodul", "USBCAN64.dll" },
#endif
};

void CanAdapters::print()
{
	for (const auto &adapter : ADAPTERS)
	{
		std::cout << "  " << std::left << std::setw(11) << adapter.driver << adapter.description;
		if (is_library_missing(adapter.library))
		{
			std::cout << " (" << adapter.library << " is not installed)";
		}
		std::cout << '\n';
	}
	std::cout << std::flush;
}

std::shared_ptr<isobus::CANHardwarePlugin> CanAdapters::create(const std::string &name, const std::string &interfaceName)
{
	const std::string driver = ("pcan" == name) ? "peak" : ("gs_usb" == name) ? "candle" : name;

	for (const auto &adapter : ADAPTERS)
	{
		if (driver != adapter.driver)
		{
			continue;
		}
		if (is_library_missing(adapter.library))
		{
			std::cerr << driver << " needs " << adapter.library << ", which comes with the adapter's driver" << std::endl;
			return nullptr;
		}
		try
		{
			return create_plugin(driver, interfaceName);
		}
		catch (const std::logic_error &)
		{
			std::cerr << "--interface has to be a number for " << driver << std::endl;
			return nullptr;
		}
	}
	std::cerr << "This build has no CAN driver named " << driver << ". It has:" << std::endl;
	print();
	return nullptr;
}

std::shared_ptr<isobus::CANHardwarePlugin> CanAdapters::create_plugin(const std::string &driver, const std::string &interfaceName)
{
#ifdef ISOBUS_PROEMIONCANLINK_AVAILABLE
	if ("proemion" == driver)
	{
		return std::make_shared<isobus::ProemionCANLinkInterface>(interfaceName);
	}
#endif
#ifdef ISOBUS_CANSUB_AVAILABLE
	if ("cansub" == driver)
	{
		const std::size_t separator = interfaceName.rfind('@');
		const int channel = (std::string::npos == separator) ? 1 : std::stoi(interfaceName.substr(separator + 1));
		return std::make_shared<isobus::CANsubPlugin>(interfaceName.substr(0, separator), static_cast<std::uint8_t>(channel));
	}
#endif
#ifdef ISOBUS_SOCKETCAN_AVAILABLE
	if ("socketcan" == driver)
	{
		return std::make_shared<isobus::SocketCANInterface>(interfaceName.empty() ? "can0" : interfaceName);
	}
#endif
	const int number = interfaceName.empty() ? 0 : std::stoi(interfaceName);
#ifdef ISOBUS_WINDOWSPCANBASIC_AVAILABLE
	if ("peak" == driver)
	{
		return std::make_shared<isobus::PCANBasicWindowsPlugin>(static_cast<WORD>(PCAN_USBBUS1 + ((number > 0) ? (number - 1) : 0)));
	}
#endif
#ifdef ISOBUS_MACCANPCAN_AVAILABLE
	if ("peak" == driver)
	{
		return std::make_shared<isobus::MacCANPCANPlugin>(PCAN_USBBUS1 + ((number > 0) ? (number - 1) : 0));
	}
#endif
#ifdef ISOBUS_WINDOWSCANDLELIGHT_AVAILABLE
	if ("candle" == driver)
	{
		return std::make_shared<isobus::CandleLightWindowsPlugin>(static_cast<std::uint8_t>(number));
	}
#endif
#ifdef _WIN32
	if ("vector" == driver)
	{
		return std::make_shared<VectorCanPlugin>(number);
	}
#endif
#ifdef ISOBUS_WINDOWSKVASERCANLIB_AVAILABLE
	if ("kvaser" == driver)
	{
		return std::make_shared<isobus::KvaserCANlibWindowsPlugin>(number);
	}
#endif
#ifdef ISOBUS_WINDOWSINNOMAKERUSB2CAN_AVAILABLE
	if ("innomaker" == driver)
	{
		return std::make_shared<isobus::InnoMakerUSB2CANWindowsPlugin>(number);
	}
#endif
#ifdef ISOBUS_TOUCAN_AVAILABLE
	if ("toucan" == driver)
	{
		return std::make_shared<isobus::TouCANPlugin>(static_cast<std::int16_t>(0), static_cast<std::uint32_t>(number));
	}
#endif
#ifdef ISOBUS_SYS_TEC_AVAILABLE
	if ("systec" == driver)
	{
		return std::make_shared<isobus::SysTecWindowsPlugin>();
	}
#endif
	static_cast<void>(number);
	return nullptr;
}

bool CanAdapters::is_library_missing(const char *library)
{
#ifdef _WIN32
	return (nullptr != library) && (nullptr == LoadLibraryA(library));
#else
	return false;
#endif
}
