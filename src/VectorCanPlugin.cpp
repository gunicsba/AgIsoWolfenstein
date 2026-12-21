#include "VectorCanPlugin.hpp"

#ifdef _WIN32

#include <chrono>
#include <cstring>
#include <iostream>
#include <thread>

#include <windows.h>

// The few definitions needed from Vector's vxlapi.h
static constexpr short XL_SUCCESS = 0;
static constexpr short XL_ERR_QUEUE_IS_EMPTY = 10;
static constexpr unsigned int XL_INTERFACE_VERSION = 3;
static constexpr unsigned int XL_BUS_TYPE_CAN = 1;
static constexpr unsigned int XL_ACTIVATE_RESET_CLOCK = 8;
static constexpr unsigned char XL_RECEIVE_MSG = 1;
static constexpr unsigned char XL_TRANSMIT_MSG = 10;
static constexpr unsigned long XL_CAN_EXT_MSG_ID = 0x80000000UL;
static constexpr unsigned short XL_CAN_NOT_DATA = 0x01 | 0x10 | 0x40 | 0x80; ///< Error, remote, and our own sent frames
static constexpr unsigned int RECEIVE_QUEUE_SIZE = 4096;
static constexpr unsigned long BITRATE = 250000;
static constexpr DWORD READ_TIMEOUT_MS = 10;

#pragma pack(push, 1)
struct VectorCanPlugin::Event
{
	unsigned char tag;
	unsigned char channelIndex;
	unsigned short transactionId;
	unsigned short portHandle;
	unsigned char flags;
	unsigned char reserved;
	std::uint64_t timestamp_ns;
	unsigned long identifier;
	unsigned short messageFlags;
	unsigned short dataLength;
	std::uint64_t reserved1;
	unsigned char data[8];
	std::uint64_t reserved2;
};
#pragma pack(pop)

struct VectorCanPlugin::Library
{
	short(__stdcall *xlOpenDriver)();
	short(__stdcall *xlOpenPort)(long *, char *, std::uint64_t, std::uint64_t *, unsigned int, unsigned int, unsigned int);
	short(__stdcall *xlClosePort)(long);
	short(__stdcall *xlCanSetChannelBitrate)(long, std::uint64_t, unsigned long);
	short(__stdcall *xlActivateChannel)(long, std::uint64_t, unsigned int, unsigned int);
	short(__stdcall *xlDeactivateChannel)(long, std::uint64_t);
	short(__stdcall *xlSetNotification)(long, void **, int);
	short(__stdcall *xlReceive)(long, unsigned int *, Event *);
	short(__stdcall *xlCanTransmit)(long, std::uint64_t, unsigned int *, void *);
	const char *(__stdcall *xlGetErrorString)(short);
	bool isLoaded = false;

	Library()
	{
		const HMODULE module = LoadLibraryA(LIBRARY);
		isLoaded = (nullptr != module) &&
		  load(module, "xlOpenDriver", xlOpenDriver) &&
		  load(module, "xlOpenPort", xlOpenPort) &&
		  load(module, "xlClosePort", xlClosePort) &&
		  load(module, "xlCanSetChannelBitrate", xlCanSetChannelBitrate) &&
		  load(module, "xlActivateChannel", xlActivateChannel) &&
		  load(module, "xlDeactivateChannel", xlDeactivateChannel) &&
		  load(module, "xlSetNotification", xlSetNotification) &&
		  load(module, "xlReceive", xlReceive) &&
		  load(module, "xlCanTransmit", xlCanTransmit) &&
		  load(module, "xlGetErrorString", xlGetErrorString) &&
		  (XL_SUCCESS == xlOpenDriver());
	}

	template<typename Function>
	static bool load(HMODULE module, const char *name, Function &function)
	{
		function = reinterpret_cast<Function>(reinterpret_cast<void (*)()>(GetProcAddress(module, name)));
		return nullptr != function;
	}
};

VectorCanPlugin::VectorCanPlugin(int channel) :
  channelMask(1ULL << (channel & 63))
{
	static_assert(48 == sizeof(Event), "has to match XLevent");
}

VectorCanPlugin::~VectorCanPlugin()
{
	close();
}

std::string VectorCanPlugin::get_name() const
{
	return "Vector";
}

bool VectorCanPlugin::get_is_valid() const
{
	return isOpen;
}

void VectorCanPlugin::open()
{
	const Library &library = get_library();
	char name[] = "AgIsoWolfenstein";
	std::uint64_t permissionMask = channelMask;

	close();
	if (!library.isLoaded)
	{
		std::cerr << "[Vector]: " << LIBRARY << " can't be used" << std::endl;
		return;
	}
	if (!succeeded(library.xlOpenPort(&port, name, channelMask, &permissionMask, RECEIVE_QUEUE_SIZE, XL_INTERFACE_VERSION, XL_BUS_TYPE_CAN), "open the channel"))
	{
		port = -1;
		return;
	}

	// Without the permission another program has set the bitrate already
	const bool canSetBitrate = 0 != (permissionMask & channelMask);
	if ((canSetBitrate && !succeeded(library.xlCanSetChannelBitrate(port, channelMask, BITRATE), "set the bitrate")) ||
	    !succeeded(library.xlSetNotification(port, &readEvent, 1), "get the receive event") ||
	    !succeeded(library.xlActivateChannel(port, channelMask, XL_BUS_TYPE_CAN, XL_ACTIVATE_RESET_CLOCK), "go on the bus"))
	{
		close();
		return;
	}
	isOpen = true;
}

void VectorCanPlugin::close()
{
	isOpen = false;
	if (-1 != port)
	{
		get_library().xlDeactivateChannel(port, channelMask);
		get_library().xlClosePort(port);
		port = -1;
		readEvent = nullptr;
	}
}

bool VectorCanPlugin::read_frame(isobus::CANMessageFrame &canFrame)
{
	if (!isOpen)
	{
		std::this_thread::sleep_for(std::chrono::milliseconds(1));
		return false;
	}

	Event event = {};
	unsigned int count = 1;
	const short status = get_library().xlReceive(port, &count, &event);

	if (XL_ERR_QUEUE_IS_EMPTY == status)
	{
		WaitForSingleObject(readEvent, READ_TIMEOUT_MS);
		return false;
	}
	if (!succeeded(status, "read"))
	{
		isOpen = false;
		return false;
	}
	if ((0 == count) || (XL_RECEIVE_MSG != event.tag) || (0 != (event.messageFlags & XL_CAN_NOT_DATA)))
	{
		return false;
	}

	canFrame.identifier = event.identifier & ~XL_CAN_EXT_MSG_ID;
	canFrame.isExtendedFrame = 0 != (event.identifier & XL_CAN_EXT_MSG_ID);
	canFrame.dataLength = static_cast<std::uint8_t>((event.dataLength > 8) ? 8 : event.dataLength);
	std::memcpy(canFrame.data, event.data, canFrame.dataLength);
	canFrame.timestamp_us = event.timestamp_ns / 1000;
	return true;
}

bool VectorCanPlugin::write_frame(const isobus::CANMessageFrame &canFrame)
{
	if (!isOpen)
	{
		return false;
	}

	Event event = {};
	unsigned int count = 1;
	event.tag = XL_TRANSMIT_MSG;
	event.identifier = canFrame.identifier | (canFrame.isExtendedFrame ? XL_CAN_EXT_MSG_ID : 0);
	event.dataLength = (canFrame.dataLength > 8) ? 8 : canFrame.dataLength;
	std::memcpy(event.data, canFrame.data, event.dataLength);
	return (XL_SUCCESS == get_library().xlCanTransmit(port, channelMask, &count, &event)) && (1 == count);
}

const VectorCanPlugin::Library &VectorCanPlugin::get_library()
{
	static const Library library;
	return library;
}

bool VectorCanPlugin::succeeded(short status, const char *what) const
{
	if (XL_SUCCESS != status)
	{
		std::cerr << "[Vector]: Unable to " << what << ": " << get_library().xlGetErrorString(status) << std::endl;
	}
	return XL_SUCCESS == status;
}

#endif
