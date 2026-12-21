#pragma once

#include <cstdint>
#include <set>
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
	void tick(std::uint32_t elapsed_ms);

	/// @brief The containers to show, everything else is hidden
	std::set<std::uint16_t> get_visible_objects() const;

	/// @param[in] newDirection 0 = north, 1 = east, 2 = south, 3 = west
	void place_player(int x, int y, int newDirection);

	bool is_wall(int x, int y) const;
	State get_state() const;
	int get_health() const;
	int get_ammo() const;
	int get_enemies_alive() const;
	int get_x() const;
	int get_y() const;

private:
	struct Enemy
	{
		int x;
		int y;
		int health;
		std::uint32_t aimTime_ms;
	};

	static constexpr int START_HEALTH = 100;
	static constexpr int START_AMMO = 20;
	static constexpr int ENEMY_HEALTH = 2;
	static constexpr int ENEMY_DAMAGE = 8;
	static constexpr std::uint32_t ENEMY_AIM_TIME_MS = 1500;

	void restart();
	void move(int steps);
	void fire();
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
