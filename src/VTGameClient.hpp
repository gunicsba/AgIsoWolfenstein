#pragma once

#include "Game.hpp"
#include "SceneRenderer.hpp"

#include "isobus/isobus/isobus_virtual_terminal_client.hpp"

#include <atomic>
#include <deque>
#include <memory>
#include <mutex>

/// @brief Turns VT input into game actions and the game state into VT commands
class VTGameClient
{
public:
	VTGameClient(std::shared_ptr<isobus::VirtualTerminalClient> client, std::shared_ptr<isobus::PartneredControlFunction> partnerVT);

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
	static constexpr std::uint32_t MOVE_REPEAT_MS = 250;
	static constexpr std::uint32_t TURN_REPEAT_MS = 600;
	static constexpr std::uint32_t FLASH_TIME_MS = 120;
	static constexpr std::uint32_t HIT_TIME_MS = 350;
	static constexpr std::size_t MAX_WAITING_MOVES = 2;

	void on_key(const isobus::VirtualTerminalClient::VTKeyEvent &event);
	void on_auxiliary_input(const isobus::VirtualTerminalClient::AuxiliaryFunctionEvent &event);
	void queue_action(Game::Action action);
	void update_axis(Axis &axis, std::uint32_t elapsed_ms, std::uint32_t repeat_ms, Game::Action positive, Game::Action negative);
	void start();
	bool take_action(Game::Action &action);
	void run_actions();
	void run_move(Game::Action action);
	void draw_changes();
	void hide_after(std::uint32_t &timer_ms, std::uint32_t elapsed_ms, std::uint16_t macroID);
	void show_message(std::uint16_t objectID, bool visible, bool &isShown);
	void send_value(std::uint16_t objectID, int value, int &lastValue);

	std::shared_ptr<isobus::VirtualTerminalClient> vt;
	SceneRenderer renderer;
	Game game;
	std::mutex actionMutex;
	std::deque<Game::Action> actions;
	Axis moveAxis;
	Axis turnAxis;
	std::atomic_bool fireHeld{ false };
	SceneRenderer::View lastView; ///< The last one given to the renderer
	bool isNextStepPrepared = false;
	bool isGameOverShown = false;
	bool isVictoryShown = false;
	int shownHealth = -1;
	int shownAmmo = -1;
	int shownEnemies = -1;
	std::uint32_t flashTime_ms = 0;
	std::uint32_t hitTime_ms = 0;
	bool wasConnected = false;
};
