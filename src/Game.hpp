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

	/// @brief Where the player looks from, in the order of SLOTS
	enum class Phase
	{
		Rest,
		OneThirdAhead,
		TwoThirdsAhead,
		TurnedRight30,
		TurnedRight60
	};

	enum class State
	{
		Playing,
		Lost,
		Won
	};

	Game();
	explicit Game(const std::vector<std::string> &map);

	/// @returns true if a shot was fired
	bool act(Action action);

	/// @brief Lets the enemies shoot
	/// @returns The side the player is hit from: 0 = front, 1 = right, 2 = back, 3 = left, or -1 if not hit
	int tick(std::uint32_t elapsed_ms);

	/// @brief The drawings that make up the view, nearest first
	std::vector<std::uint16_t> get_view(Phase phase) const;

	/// @param[in] newDirection 0 = north, 1 = east, 2 = south, 3 = west
	void place_player(int x, int y, int newDirection);

	bool is_wall(int x, int y) const;
	State get_state() const;
	int get_health() const;
	int get_ammo() const;
	int get_enemies_alive() const;
	int get_x() const;
	int get_y() const;
	int get_direction() const;

private:
	struct Enemy
	{
		int x;
		int y;
		int health;
		std::uint32_t aimTime_ms;
	};

	static constexpr int START_HEALTH = 100;
	static constexpr int ENEMY_HEALTH = 2;
	static constexpr int ENEMY_DAMAGE = 8;
	static constexpr int ENEMY_RANGE = 4;
	static constexpr std::uint32_t ENEMY_AIM_TIME_MS = 1500;

	void restart();
	void move(int steps);
	void fire();
	int get_picture(int x, int y, int side) const;
	bool can_see_player(const Enemy &enemy) const;
	const Enemy *find_enemy(int x, int y) const;

	std::vector<std::string> map;
	std::vector<Enemy> enemies;
	int playerX = 1;
	int playerY = 1;
	int direction = 0;
	int health = START_HEALTH;
	int ammo = START_AMMO;
};
