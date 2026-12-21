#pragma once

#include "ObjectIDs.hpp"

#include "isobus/isobus/isobus_virtual_terminal_client.hpp"

#include <array>
#include <atomic>
#include <memory>

/// @brief Changes the background of the soft keys while they are pressed, on the VT, the keyboard or a joystick
class KeyLights
{
public:
	explicit KeyLights(std::shared_ptr<isobus::VirtualTerminalClient> client);

	/// @brief Can be called from any thread
	void set_pressed(std::uint16_t keyID, bool isPressed);

	/// @brief Sends what has changed, call it cyclically
	void update(std::uint32_t elapsed_ms);

	/// @brief Forgets what the VT shows, and turns all the lights off
	void reset();

private:
	struct Light
	{
		std::atomic_bool isPressed{ false };
		std::atomic_bool isRequested{ false }; ///< Stays set after a press that is over already
		bool isOn = false;
		std::uint32_t time_ms = 0; ///< Since it was turned on
	};

	static constexpr std::uint32_t MIN_TIME_MS = 150; ///< So that a short press can be seen too
	static constexpr std::uint16_t FIRST_KEY = ids::KEY_FORWARD;

	void send(std::size_t index);

	std::shared_ptr<isobus::VirtualTerminalClient> vt;
	std::array<Light, NUMBER_OF_KEYS> lights;
};
