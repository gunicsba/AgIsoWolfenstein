#pragma once

#include "Game.hpp"
#include "KeyLights.hpp"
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
	enum class Button
	{
		Forward,
		Back,
		Left,
		Right,
		Fire
	};

	VTGameClient(std::shared_ptr<isobus::VirtualTerminalClient> client, std::shared_ptr<isobus::PartneredControlFunction> partnerVT);

	/// @brief Runs the game, call it cyclically
	void update(std::uint32_t elapsed_ms);

	/// @brief A key of the keyboard or an AUX-N switch, moves repeat while it is held
	void press_button(Button button, bool isPressed);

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
	static constexpr std::uint32_t TURN_REPEAT_MS = 300;
	static constexpr std::uint32_t TURN_TIME_MS = 60; ///< For each view of a turn
	static constexpr std::uint32_t STEP_TIME_MS = 120; ///< For each of the three views of a step
	static constexpr std::uint32_t SLANTED_STEP_TIME_MS = 210; ///< For each of the four views of a step that is 2.2 times as long
	static constexpr std::uint32_t FLASH_TIME_MS = 120;
	static constexpr std::uint32_t THROW_TIME_MS = 80; ///< For each of its three pictures
	static constexpr int THROW_PICTURES = 3;
	static constexpr int NUMBER_OF_THEMES = 3;
	static constexpr const char *THEME_FILE = "theme.txt";
	static constexpr int GOOD_HEALTH = 80; ///< Above this the bar is green
	static constexpr int LOW_HEALTH = 30; ///< Below this the bar is red
	static constexpr std::uint32_t HIT_TIME_MS = 350;
	static constexpr std::uint32_t MOVE_WAIT_TIME_MS = 200; ///< A press during a move is forgotten after this

	void on_key(const isobus::VirtualTerminalClient::VTKeyEvent &event);
	void on_auxiliary_input(const isobus::VirtualTerminalClient::AuxiliaryFunctionEvent &event);
	static void hold_axis(Axis &axis, int position, bool isPressed);
	void queue_action(Game::Action action);
	void update_axis(Axis &axis, std::uint32_t elapsed_ms, std::uint32_t repeat_ms, Game::Action positive, Game::Action negative);
	void start();
	static bool is_move(Game::Action action);
	void forget_old_move(std::uint32_t elapsed_ms);
	bool take_action(Game::Action &action);
	void run_actions();
	void run_move(Game::Action action);
	void start_shot();
	void update_shot(std::uint32_t elapsed_ms);
	void load_theme();
	void change_theme();
	void send_theme();
	void draw_changes();
	void show_hit(int side);
	void update_hit(std::uint32_t elapsed_ms);
	void show_message(std::uint16_t objectID, bool visible, bool &isShown);
	/// @returns Which of the three bars belongs to the health
	static int get_health_colour(int health);
	void send_date();
	void send_value(std::uint16_t objectID, int value, int &lastValue);

	std::shared_ptr<isobus::VirtualTerminalClient> vt;
	SceneRenderer renderer;
	KeyLights keyLights;
	Game game;
	std::mutex actionMutex;
	std::deque<Game::Action> actions; ///< At most one of them is a move
	std::uint32_t moveWaitTime_ms = 0;
	Axis moveAxis;
	Axis turnAxis;
	std::atomic_bool fireHeld{ false };
	SceneRenderer::View lastView; ///< The last one given to the renderer
	bool isNextStepPrepared = false;
	bool isGameOverShown = false;
	bool isVictoryShown = false;
	int shownHealth = -1;
	int shownHealthBar = -1;
	int shownAmmo = -1;
	int shownEnemies = -1;
	int shownMinutes = -1;
	int shownSeconds = -1;
	std::string shownDate;
	std::uint32_t shotTime_ms = 0; ///< Until the next picture of the shot
	int shotPictures = 1;
	int shotPicturesLeft = 0;
	std::uint16_t firstShotPicture = ids::SNOWBALL;
	std::atomic_bool isThemeChangeRequested{ false };
	std::uint32_t hitTime_ms = 0;
	std::uint16_t shownHit = ids::HIT;
	bool wasConnected = false;
};
