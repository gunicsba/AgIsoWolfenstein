#include "Game.hpp"
#include "ObjectIDs.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>

static constexpr std::array<int, 8> STEP_X = { 0, 1, 1, 1, 0, -1, -1, -1 };
static constexpr std::array<int, 8> STEP_Y = { -1, -1, 0, 1, 1, 1, 0, -1 };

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
				direction = (direction + DIRECTIONS - 1) % DIRECTIONS;
				break;
			case Action::TurnRight:
				direction = (direction + 1) % DIRECTIONS;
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

	// The player doesn't fit between two walls that touch at a corner, nor past one corner
	if (!is_wall(x, y) && !is_wall(playerX, y) && !is_wall(x, playerY) && ((nullptr == enemy) || (enemy->health <= 0)))
	{
		playerX = x;
		playerY = y;
	}
}

void Game::fire()
{
	ammo--;
	for (int x = playerX, y = playerY; is_open(x, y, direction);)
	{
		x += STEP_X[direction];
		y += STEP_Y[direction];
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
		const int heading = get_shooting_direction(enemy);

		enemy.aimTime_ms = (heading >= 0) ? enemy.aimTime_ms + elapsed_ms : 0;
		if (enemy.aimTime_ms >= ENEMY_AIM_TIME_MS)
		{
			constexpr std::array<int, DIRECTIONS> SIDES = { 0, 1, 1, 1, 2, 3, 3, 3 };

			enemy.aimTime_ms = 0;
			health = std::max(0, health - ENEMY_DAMAGE);
			hitSide = SIDES[(heading - direction + DIRECTIONS) % DIRECTIONS];
		}
	}
	return hitSide;
}

bool Game::is_open(int x, int y, int heading) const
{
	const int nextX = x + STEP_X[heading];
	const int nextY = y + STEP_Y[heading];

	return !is_wall(nextX, nextY) && (!is_wall(x, nextY) || !is_wall(nextX, y));
}

int Game::get_shooting_direction(const Enemy &enemy) const
{
	for (int heading = 0; (enemy.health > 0) && (heading < DIRECTIONS); heading++)
	{
		int x = playerX;
		int y = playerY;
		for (int i = 0; (i < ENEMY_RANGE) && is_open(x, y, heading); i++)
		{
			x += STEP_X[heading];
			y += STEP_Y[heading];
			if ((x == enemy.x) && (y == enemy.y))
			{
				return heading;
			}
		}
	}
	return -1;
}

std::vector<std::uint16_t> Game::get_view(Phase phase) const
{
	std::vector<std::uint16_t> view;
	std::array<bool, VIEW_WIDTH> covered = {};
	// The diagonal directions are drawn as the straight one to their left, turned by 45 degrees
	const int ahead = direction - direction % 2;
	const int right = (ahead + 2) % DIRECTIONS;
	const int phaseIndex = static_cast<int>(phase) + (direction % 2) * PHASES_PER_DIRECTION;

	// Every wall reaches higher than the ones behind it, so a covered column hides all that follow
	for (const auto &slot : SLOTS[phaseIndex])
	{
		const int x = playerX + slot.depth * STEP_X[ahead] + slot.lateral * STEP_X[right];
		const int y = playerY + slot.depth * STEP_Y[ahead] + slot.lateral * STEP_Y[right];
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
				view.push_back(static_cast<std::uint16_t>(slot.objectID + static_cast<int>(theme)));
			}
		}
		else
		{
			// The side of the wall that is seen, relative to the player
			const int side = (SlotKind::Front == slot.kind) ? 2 : ((SlotKind::Back == slot.kind) ? 0 : ((slot.lateral > 0) ? 3 : 1));
			const int picture = slot.hasPictures ? get_picture(x, y, (ahead / 2 + side) % 4) : 0;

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

void Game::set_theme(Theme newTheme)
{
	theme = newTheme;
}

Game::Theme Game::get_theme() const
{
	return theme;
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
