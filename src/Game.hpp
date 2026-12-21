#pragma once

#include "ObjectIDs.hpp"

#include <cstdint>
#include <string>
#include <vector>

/// @brief The game rules, without any ISOBUS in them
class Game
{
public:
	enum class Action
	{
		Forward,
		Back,
		TurnLeft,
		TurnRight,
		Fire,
		NewGame
	};

	/// @brief What the enemies look like, in the order of their drawings
	enum class Theme
	{
		Scarecrows,
		Snowballs,
		Wrenches
	};

	enum class Step
	{
		None,
		Full,
		Short ///< To the next cell, when a wall is in the way of a slanted step
	};

	enum class State
	{
		Playing,
		Lost,
		Won
	};

	Game();
	/// @param[in] map '#' wall, 'E' enemy, 'P' player start, 'F' food, 'D' drink
	explicit Game(const std::vector<std::string> &map);

	/// @returns true if a shot was fired
	bool act(Action action);

	/// @brief Lets the enemies shoot
	/// @returns The side the player is hit from: 0 = front, 1 = right, 2 = back, 3 = left, or -1 if not hit
	int tick(std::uint32_t elapsed_ms);

	/// @brief The drawings that make up the view of the player, nearest first
	std::vector<std::uint16_t> get_view() const;
	/// @brief The views on the way of a step ahead
	std::vector<std::vector<std::uint16_t>> get_step_views() const;
	/// @brief The view halfway to the next direction
	std::vector<std::uint16_t> get_turning_view() const;
	bool is_slanted() const;

	/// @param[in] newDirection In steps of 30 degrees, 0 = north, 3 = east
	void place_player(int x, int y, int newDirection);

	void set_theme(Theme newTheme);
	Theme get_theme() const;

	/// @returns true if something was picked up since the last call
	bool take_pickup_event();

	/// @brief How the last action moved the player
	Step get_last_step() const;

	bool is_wall(int x, int y) const;
	State get_state() const;
	int get_health() const;
	int get_ammo() const;
	int get_enemies_alive() const;
	/// @returns How many living enemies are drawn in the view of the player
	int get_enemies_in_view() const;
	int get_x() const;
	int get_y() const;
	int get_direction() const;
	/// @brief The time since the first action, until the game ends
	std::uint32_t get_play_time_ms() const;

private:
	struct Enemy
	{
		int x;
		int y;
		int health;
		std::uint32_t aimTime_ms;
		int colour; ///< Of the overalls of a technician
	};

	/// @brief Food refills the ammunition, a drink the health
	struct Item
	{
		int x;
		int y;
		bool isFood;
		bool isTaken;
	};

	static constexpr int DIRECTIONS = 12;
	static constexpr int DIRECTIONS_PER_QUARTER = 3;
	static constexpr int START_HEALTH = 100;
	static constexpr int ENEMY_HEALTH = 2;
	static constexpr int ENEMY_DAMAGE = 8;
	static constexpr int DRINK_HEALTH = 30;
	static constexpr int FOOD_AMMO = 15;
	static constexpr int ENOUGH_SUPPLY = 90; ///< Above this, food and drinks are left for later
	static constexpr double ENEMY_RANGE = 4.5;
	static constexpr double PLAYER_RANGE = 7.0;
	static constexpr double AIM_TOLERANCE_DEGREES = 16.0; ///< More than half a turn, so that every enemy can be aimed at
	static constexpr double AIM_TOLERANCE_CELLS = 0.5; ///< For enemies that are close
	static constexpr std::uint32_t ENEMY_AIM_TIME_MS = 2000;

	std::vector<std::uint16_t> get_phase_view(int phase) const;
	void restart();
	/// @brief Gives the technicians different colours in a random order
	void choose_colours();
	void move(int sign);
	bool enter(int x, int y) const;
	void pick_up();
	void fire();
	int get_picture(int x, int y, int side) const;
	/// @brief Checks if no wall is between the player and a cell
	bool can_see(int x, int y) const;
	/// @returns Degrees to the right of where the player looks, from -180 to 180
	double get_bearing(int x, int y) const;
	double get_distance(int x, int y) const;
	const Enemy *find_enemy(int x, int y) const;
	static bool is_living_enemy_in(const Slot &slot, const std::vector<std::uint16_t> &view);
	bool is_drawn(SlotKind kind, int x, int y) const;

	std::vector<std::string> map;
	std::vector<Enemy> enemies;
	std::vector<Item> items;
	Step lastStep = Step::None;
	bool hasPickedUp = false;
	bool hasStarted = false;
	std::uint32_t playTime_ms = 0;
	Theme theme = Theme::Scarecrows;
	int playerX = 1;
	int playerY = 1;
	int direction = 0;
	int health = START_HEALTH;
	int ammo = START_AMMO;
};
