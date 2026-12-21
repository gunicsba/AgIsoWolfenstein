#include "Game.hpp"
#include "ObjectIDs.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>

static constexpr std::array<int, 4> STEP_X = { 0, 1, 0, -1 };
static constexpr std::array<int, 4> STEP_Y = { -1, 0, 1, 0 };

// '#' wall, 'E' enemy, 'P' player start
static const std::vector<std::string> DEFAULT_MAP = {
	"########################",
	"#......##......#.......#",
	"#......##......#.......#",
	"#..E.......E.......E...#",
	"#..............#.......#",
	"#......##......#.......#",
	"####..#####..#####..####",
	"####..#####..#####..####",
	"#......................#",
	"#......................#",
	"#..##......##......##..#",
	"#..##..E...##...E..##..#",
	"#......................#",
	"#......................#",
	"####..#####..#####..####",
	"#......#........#......#",
	"#......#........#......#",
	"#..E.......##.......E..#",
	"#..........##..........#",
	"#......#........#......#",
	"#......#...E....#......#",
	"####..####....####..####",
	"#P.....................#",
	"#..................E...#",
	"########################",
};

Game::Game() :
  Game(DEFAULT_MAP)
{
}

Game::Game(const std::vector<std::string> &map) :
  map(map)
{
	restart();
}

void Game::restart()
{
	enemies.clear();
	health = START_HEALTH;
	ammo = START_AMMO;
	direction = 0;
	for (int y = 0; y < static_cast<int>(map.size()); y++)
	{
		for (int x = 0; x < static_cast<int>(map[y].size()); x++)
		{
			if ('E' == map[y][x])
			{
				enemies.push_back({ x, y, ENEMY_HEALTH, 0 });
			}
			else if ('P' == map[y][x])
			{
				playerX = x;
				playerY = y;
			}
		}
	}
}

bool Game::act(Action action)
{
	bool fired = false;

	if (Action::NewGame == action)
	{
		restart();
	}
	else if (State::Playing == get_state())
	{
		switch (action)
		{
			case Action::Forward:
				move(1);
				break;
			case Action::Back:
				move(-1);
				break;
			case Action::TurnLeft:
				direction = (direction + 3) % 4;
				break;
			case Action::TurnRight:
				direction = (direction + 1) % 4;
				break;
			case Action::Fire:
				if (ammo > 0)
				{
					fire();
					fired = true;
				}
				break;
			default:
				break;
		}
	}
	return fired;
}

void Game::move(int steps)
{
	const int x = playerX + steps * STEP_X[direction];
	const int y = playerY + steps * STEP_Y[direction];
	const Enemy *enemy = find_enemy(x, y);

	if (!is_wall(x, y) && ((nullptr == enemy) || (enemy->health <= 0)))
	{
		playerX = x;
		playerY = y;
	}
}

void Game::fire()
{
	ammo--;
	for (int x = playerX, y = playerY; !is_wall(x, y); x += STEP_X[direction], y += STEP_Y[direction])
	{
		for (auto &enemy : enemies)
		{
			if ((enemy.x == x) && (enemy.y == y) && (enemy.health > 0))
			{
				enemy.health--;
				return;
			}
		}
	}
}

int Game::tick(std::uint32_t elapsed_ms)
{
	int hitSide = -1;

	if (State::Playing != get_state())
	{
		return hitSide;
	}
	for (auto &enemy : enemies)
	{
		enemy.aimTime_ms = can_see_player(enemy) ? enemy.aimTime_ms + elapsed_ms : 0;
		if (enemy.aimTime_ms >= ENEMY_AIM_TIME_MS)
		{
			enemy.aimTime_ms = 0;
			health = std::max(0, health - ENEMY_DAMAGE);
			for (int side = 0; side < 4; side++)
			{
				const int heading = (direction + side) % 4;
				if (((enemy.x - playerX) * STEP_X[heading] + (enemy.y - playerY) * STEP_Y[heading]) > 0)
				{
					hitSide = side;
				}
			}
		}
	}
	return hitSide;
}

bool Game::can_see_player(const Enemy &enemy) const
{
	const int dx = playerX - enemy.x;
	const int dy = playerY - enemy.y;
	const int distance = std::abs(dx) + std::abs(dy);
	bool retVal = (enemy.health > 0) && ((0 == dx) || (0 == dy)) && (distance > 0) && (distance <= ENEMY_RANGE);

	for (int i = 1; retVal && (i < distance); i++)
	{
		retVal = !is_wall(enemy.x + i * dx / distance, enemy.y + i * dy / distance);
	}
	return retVal;
}

std::vector<std::uint16_t> Game::get_view(Phase phase) const
{
	std::vector<std::uint16_t> view;
	std::array<bool, VIEW_WIDTH> covered = {};
	const int right = (direction + 1) % 4;

	// Every wall reaches higher than the ones behind it, so a covered column hides all that follow
	for (const auto &slot : SLOTS[static_cast<int>(phase)])
	{
		const int x = playerX + slot.depth * STEP_X[direction] + slot.lateral * STEP_X[right];
		const int y = playerY + slot.depth * STEP_Y[direction] + slot.lateral * STEP_Y[right];
		const auto first = covered.begin() + slot.left;
		const auto last = covered.begin() + slot.right;
		const bool isEnemy = (SlotKind::Enemy == slot.kind) || (SlotKind::DeadEnemy == slot.kind);

		if ((isEnemy == is_wall(x, y)) || (last == std::find(first, last, false)))
		{
			continue;
		}
		if (isEnemy)
		{
			const Enemy *enemy = find_enemy(x, y);
			if ((nullptr != enemy) && ((enemy->health > 0) == (SlotKind::Enemy == slot.kind)))
			{
				view.push_back(slot.objectID);
			}
		}
		else
		{
			// The side of the wall that is seen, relative to the player
			const int side = (SlotKind::Front == slot.kind) ? 2 : ((SlotKind::Back == slot.kind) ? 0 : ((slot.lateral > 0) ? 3 : 1));
			const int picture = slot.hasPictures ? get_picture(x, y, (direction + side) % 4) : 0;

			view.push_back(static_cast<std::uint16_t>(slot.objectID + picture));
			std::fill(first, last, true);
		}
	}
	return view;
}

int Game::get_picture(int x, int y, int side) const
{
	const std::uint32_t hash = (x * 73856093U) ^ (y * 19349663U) ^ (side * 83492791U);
	const int value = static_cast<int>((hash >> 7) % 8U);
	return (value <= NUMBER_OF_PICTURES) ? value : 0;
}

void Game::place_player(int x, int y, int newDirection)
{
	playerX = x;
	playerY = y;
	direction = newDirection;
}

bool Game::is_wall(int x, int y) const
{
	return (y < 0) || (y >= static_cast<int>(map.size())) || (x < 0) || (x >= static_cast<int>(map[y].size())) || ('#' == map[y][x]);
}

const Game::Enemy *Game::find_enemy(int x, int y) const
{
	for (const auto &enemy : enemies)
	{
		if ((enemy.x == x) && (enemy.y == y))
		{
			return &enemy;
		}
	}
	return nullptr;
}

Game::State Game::get_state() const
{
	if (health <= 0)
	{
		return State::Lost;
	}
	return (0 == get_enemies_alive()) ? State::Won : State::Playing;
}

int Game::get_health() const
{
	return health;
}

int Game::get_ammo() const
{
	return ammo;
}

int Game::get_enemies_alive() const
{
	int count = 0;
	for (const auto &enemy : enemies)
	{
		count += (enemy.health > 0) ? 1 : 0;
	}
	return count;
}

int Game::get_x() const
{
	return playerX;
}

int Game::get_y() const
{
	return playerY;
}

int Game::get_direction() const
{
	return direction;
}
