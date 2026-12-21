#pragma once

#include "Game.hpp"

#include "isobus/isobus/isobus_virtual_terminal_client.hpp"

#include <atomic>
#include <deque>
#include <memory>
#include <mutex>

/// @brief Turns VT input into game actions and the game state into VT commands
class VTGameClient
{
public:
	explicit VTGameClient(std::shared_ptr<isobus::VirtualTerminalClient> client);

	/// @brief Runs the game, call it cyclically
	void update(std::uint32_t elapsed_ms);

private:
	/// @brief A joystick axis that repeats its action while it is held
	struct Axis
	{
		std::atomic<int> position{ 0 }; ///< -1, 0 or 1
		int lastPosition = 0;
		std::uint32_t heldTime_ms = 0;
	};

	static constexpr std::uint16_t AXIS_LOW = 16000; ///< About 25 % of 0xFAFF
	static constexpr std::uint16_t AXIS_HIGH = 48000; ///< About 75 % of 0xFAFF
	static constexpr std::uint32_t AXIS_REPEAT_MS = 450;
	static constexpr std::uint32_t FLASH_TIME_MS = 120;

	void on_key(const isobus::VirtualTerminalClient::VTKeyEvent &event);
	void on_auxiliary_input(const isobus::VirtualTerminalClient::AuxiliaryFunctionEvent &event);
	void queue_action(Game::Action action);
	void update_axis(Axis &axis, std::uint32_t elapsed_ms, Game::Action positive, Game::Action negative);
	void run_actions();
	void draw();
	void send_value(std::uint16_t objectID, int value, int &lastValue);

	std::shared_ptr<isobus::VirtualTerminalClient> vt;
	Game game;
	std::mutex actionMutex;
	std::deque<Game::Action> actions;
	Axis moveAxis;
	Axis turnAxis;
	std::atomic_bool fireHeld{ false };
	std::set<std::uint16_t> shownObjects;
	int shownHealth = -1;
	int shownAmmo = -1;
	int shownEnemies = -1;
	std::uint32_t flashTime_ms = 0;
	bool wasConnected = false;
};
