#include "Game.hpp"
#include "ObjectIDs.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <random>

static constexpr std::array<int, 4> STEP_X = { 0, 1, 0, -1 };
static constexpr std::array<int, 4> STEP_Y = { -1, 0, 1, 0 };

static const std::vector<std::string> DEFAULT_MAP = {
	"########################",
	"#D.....##.....F#......D#",
	"#......##......#.......#",
	"#..E.......E.......E...#",
	"#..............#.......#",
	"#.....F##......#.......#",
	"####..#####..#####..####",
	"####..#####..#####..####",
	"#...........D..........#",
	"#.....................F#",
	"#..##......##......##..#",
	"#..##..E...##...E..##..#",
	"#......................#",
	"#.........F............#",
	"####..#####..#####..####",
	"#......#........#...F..#",
	"#F.....#........#......#",
	"#..E.......##.......E..#",
	"#..........##.........D#",
	"#......#........#......#",
	"#......#D..E....#......#",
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
	items.clear();
	hasStarted = false;
	playTime_ms = 0;
	health = START_HEALTH;
	ammo = START_AMMO;
	direction = 0;
	for (int y = 0; y < static_cast<int>(map.size()); y++)
	{
		for (int x = 0; x < static_cast<int>(map[y].size()); x++)
		{
			if ('E' == map[y][x])
			{
				enemies.push_back({ x, y, ENEMY_HEALTH, 0, 0 });
			}
			else if (('F' == map[y][x]) || ('D' == map[y][x]))
			{
				items.push_back({ x, y, 'F' == map[y][x], false });
			}
			else if ('P' == map[y][x])
			{
				playerX = x;
				playerY = y;
			}
		}
	}
	choose_colours();
}

void Game::choose_colours()
{
	std::vector<int> colours;
	for (std::size_t i = 0; i < std::max<std::size_t>(enemies.size(), NUMBER_OF_OVERALLS); i++)
	{
		colours.push_back(static_cast<int>(i) % NUMBER_OF_OVERALLS);
	}
	std::shuffle(colours.begin(), colours.end(), std::mt19937(std::random_device()()));
	for (std::size_t i = 0; i < enemies.size(); i++)
	{
		enemies[i].colour = colours[i];
	}
}

bool Game::act(Action action)
{
	bool fired = false;
	lastStep = Step::None;

	if (Action::NewGame == action)
	{
		restart();
	}
	else if (State::Playing == get_state())
	{
		hasStarted = true;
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

void Game::move(int sign)
{
	// The cells on the way in each of the three directions, to the right and ahead. The last one is where the step ends.
	static const std::vector<std::array<int, 2>> PATHS[DIRECTIONS_PER_QUARTER] = {
		{ { 0, 1 } },
		{ { 0, 1 }, { 1, 1 }, { 1, 2 } },
		{ { 1, 0 }, { 1, 1 }, { 2, 1 } },
	};
	const int ahead = direction / DIRECTIONS_PER_QUARTER;
	const int right = (ahead + 1) % 4;
	const int startX = playerX;
	const int startY = playerY;
	const auto &path = PATHS[direction % DIRECTIONS_PER_QUARTER];
	std::size_t freeCells = 0;

	while ((freeCells < path.size()) &&
	       enter(startX + sign * (path[freeCells][0] * STEP_X[right] + path[freeCells][1] * STEP_X[ahead]),
	             startY + sign * (path[freeCells][0] * STEP_Y[right] + path[freeCells][1] * STEP_Y[ahead])))
	{
		freeCells++;
	}
	if (0 != freeCells)
	{
		lastStep = (path.size() == freeCells) ? Step::Full : Step::Short;
		const std::size_t cellsToGo = (Step::Full == lastStep) ? freeCells : 1;
		for (std::size_t i = 0; i < cellsToGo; i++)
		{
			playerX = startX + sign * (path[i][0] * STEP_X[right] + path[i][1] * STEP_X[ahead]);
			playerY = startY + sign * (path[i][0] * STEP_Y[right] + path[i][1] * STEP_Y[ahead]);
			pick_up();
		}
	}
}

bool Game::enter(int x, int y) const
{
	const Enemy *enemy = find_enemy(x, y);
	return !is_wall(x, y) && ((nullptr == enemy) || (enemy->health <= 0));
}

void Game::pick_up()
{
	for (auto &item : items)
	{
		int &supply = item.isFood ? ammo : health;
		const int most = item.isFood ? MAX_AMMO : START_HEALTH;

		if ((item.x == playerX) && (item.y == playerY) && !item.isTaken && (supply <= ENOUGH_SUPPLY))
		{
			supply = std::min(most, supply + (item.isFood ? FOOD_AMMO : DRINK_HEALTH));
			item.isTaken = true;
			hasPickedUp = true;
		}
	}
}

bool Game::take_pickup_event()
{
	const bool retVal = hasPickedUp;
	hasPickedUp = false;
	return retVal;
}

Game::Step Game::get_last_step() const
{
	return lastStep;
}

void Game::fire()
{
	Enemy *target = nullptr;

	ammo--;
	for (auto &enemy : enemies)
	{
		const double distance = get_distance(enemy.x, enemy.y);
		const double bearing = std::abs(get_bearing(enemy.x, enemy.y));
		const double pi = std::acos(-1.0);
		const bool isAimedAt = (bearing <= AIM_TOLERANCE_DEGREES) || ((bearing < 90.0) && (distance * std::sin(bearing * pi / 180.0) <= AIM_TOLERANCE_CELLS));

		if ((enemy.health > 0) && (distance <= PLAYER_RANGE) && isAimedAt && can_see(enemy.x, enemy.y) &&
		    ((nullptr == target) || (distance < get_distance(target->x, target->y))))
		{
			target = &enemy;
		}
	}
	if (nullptr != target)
	{
		target->health--;
	}
}

int Game::tick(std::uint32_t elapsed_ms)
{
	int hitSide = -1;

	if (State::Playing != get_state())
	{
		return hitSide;
	}
	playTime_ms += hasStarted ? elapsed_ms : 0;
	for (auto &enemy : enemies)
	{
		const bool canShoot = (enemy.health > 0) && (get_distance(enemy.x, enemy.y) <= ENEMY_RANGE) && can_see(enemy.x, enemy.y);

		enemy.aimTime_ms = canShoot ? enemy.aimTime_ms + elapsed_ms : 0;
		if (enemy.aimTime_ms >= ENEMY_AIM_TIME_MS)
		{
			enemy.aimTime_ms = 0;
			health = std::max(0, health - ENEMY_DAMAGE);
			hitSide = (static_cast<int>(std::floor((get_bearing(enemy.x, enemy.y) + 45.0) / 90.0)) + 4) % 4;
		}
	}
	return hitSide;
}

bool Game::can_see(int x, int y) const
{
	const int samples = static_cast<int>(get_distance(x, y) * 10.0);

	for (int i = 1; i < samples; i++)
	{
		const double part = static_cast<double>(i) / samples;
		if (is_wall(static_cast<int>(std::floor(playerX + part * (x - playerX) + 0.5)), static_cast<int>(std::floor(playerY + part * (y - playerY) + 0.5))))
		{
			return false;
		}
	}
	return true;
}

double Game::get_bearing(int x, int y) const
{
	const double degrees = std::atan2(x - playerX, playerY - y) * 180.0 / std::acos(-1.0) - direction * 360.0 / DIRECTIONS;
	return std::remainder(degrees, 360.0);
}

double Game::get_distance(int x, int y) const
{
	return std::hypot(x - playerX, y - playerY);
}

std::vector<std::uint16_t> Game::get_view() const
{
	return get_phase_view(0);
}

std::vector<std::vector<std::uint16_t>> Game::get_step_views() const
{
	std::vector<std::vector<std::uint16_t>> views;
	for (int i = 1; i <= STEP_VIEWS[direction % DIRECTIONS_PER_QUARTER]; i++)
	{
		views.push_back(get_phase_view(i));
	}
	return views;
}

std::vector<std::uint16_t> Game::get_turning_view() const
{
	return get_phase_view(STEP_VIEWS[direction % DIRECTIONS_PER_QUARTER] + 1);
}

bool Game::is_slanted() const
{
	return 0 != (direction % DIRECTIONS_PER_QUARTER);
}

std::uint32_t Game::get_play_time_ms() const
{
	return playTime_ms;
}

std::vector<std::uint16_t> Game::get_phase_view(int phase) const
{
	std::vector<std::uint16_t> view;
	std::array<bool, VIEW_WIDTH> covered = {};
	// The slanted directions are drawn as the straight one to their left, turned to the right
	const int ahead = direction / DIRECTIONS_PER_QUARTER;
	const int right = (ahead + 1) % 4;
	const int phaseIndex = FIRST_PHASE[direction % DIRECTIONS_PER_QUARTER] + phase;

	// Every wall reaches higher than the ones behind it, so a covered column hides all that follow
	for (const auto &slot : SLOTS[phaseIndex])
	{
		const int x = playerX + slot.depth * STEP_X[ahead] + slot.lateral * STEP_X[right];
		const int y = playerY + slot.depth * STEP_Y[ahead] + slot.lateral * STEP_Y[right];
		const auto first = covered.begin() + slot.left;
		const auto last = covered.begin() + slot.right;
		const bool isWall = (SlotKind::Front == slot.kind) || (SlotKind::Back == slot.kind) || (SlotKind::Side == slot.kind);

		if ((isWall != is_wall(x, y)) || (last == std::find(first, last, false)))
		{
			continue;
		}
		if (!isWall)
		{
			if (is_drawn(slot.kind, x, y))
			{
				const Enemy *enemy = find_enemy(x, y);
				const bool isTechnician = (Theme::Wrenches == theme) && ((SlotKind::Enemy == slot.kind) || (SlotKind::DeadEnemy == slot.kind));
				view.push_back(static_cast<std::uint16_t>(slot.objectID + static_cast<int>(theme) + (isTechnician ? enemy->colour : 0)));
			}
		}
		else
		{
			// The side of the wall that is seen, relative to the player
			const int side = (SlotKind::Front == slot.kind) ? 2 : ((SlotKind::Back == slot.kind) ? 0 : ((slot.lateral > 0) ? 3 : 1));
			const int picture = slot.hasPictures ? get_picture(x, y, (ahead + side) % 4) : 0;

			view.push_back(static_cast<std::uint16_t>(slot.objectID + picture));
			std::fill(first, last, true);
		}
	}
	return view;
}

bool Game::is_drawn(SlotKind kind, int x, int y) const
{
	const Enemy *enemy = find_enemy(x, y);

	if ((SlotKind::Enemy == kind) || (SlotKind::DeadEnemy == kind))
	{
		return (nullptr != enemy) && ((enemy->health > 0) == (SlotKind::Enemy == kind));
	}
	return std::any_of(items.begin(), items.end(), [&](const Item &item) { return (item.x == x) && (item.y == y) && !item.isTaken && (item.isFood == (SlotKind::Food == kind)); });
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

int Game::get_enemies_in_view() const
{
	const auto view = get_view();
	const auto &slots = SLOTS[FIRST_PHASE[direction % DIRECTIONS_PER_QUARTER]];

	return static_cast<int>(std::count_if(slots.begin(), slots.end(), [&view](const Slot &slot) { return is_living_enemy_in(slot, view); }));
}

bool Game::is_living_enemy_in(const Slot &slot, const std::vector<std::uint16_t> &view)
{
	// The drawings of all the themes and colours follow each other
	const int drawings = static_cast<int>(Theme::Wrenches) + NUMBER_OF_OVERALLS;

	return (SlotKind::Enemy == slot.kind) &&
	  std::any_of(view.begin(), view.end(), [&](std::uint16_t objectID) { return (objectID >= slot.objectID) && (objectID < slot.objectID + drawings); });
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
