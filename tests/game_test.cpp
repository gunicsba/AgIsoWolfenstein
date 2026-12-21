#include "Game.hpp"
#include "ObjectIDs.hpp"

#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <iterator>

static int failures = 0;

static void check(bool condition, const char *what)
{
	if (!condition)
	{
		std::cout << "FAILED: " << what << std::endl;
		failures++;
	}
}

static void test_rules()
{
	Game game({ "#####", "#E..#", "###.#", "###P#", "#####" });
	game.act(Game::Action::Forward);
	check(2 == game.get_y(), "forward moves one cell north");
	game.act(Game::Action::Forward);
	game.act(Game::Action::Forward);
	check(1 == game.get_y(), "a wall stops the player");

	game.act(Game::Action::TurnLeft);
	check(1 == game.get_visible_objects().count(ids::ENEMY_BASE + 2), "the enemy is seen two cells ahead");
	game.tick(1500);
	check(92 == game.get_health(), "an enemy in line of sight hits");

	check(game.act(Game::Action::Fire), "a shot is fired");
	check(Game::State::Playing == game.get_state(), "one hit is not enough");
	game.act(Game::Action::Fire);
	check(Game::State::Won == game.get_state(), "two hits win");
	check(18 == game.get_ammo(), "each shot costs ammo");
	check(1 == game.get_visible_objects().count(ids::DEAD_ENEMY_BASE + 2), "the dead enemy is drawn");

	game.act(Game::Action::NewGame);
	check((1 == game.get_enemies_alive()) && (100 == game.get_health()) && (3 == game.get_y()), "new game resets");
	game.act(Game::Action::Forward);
	game.act(Game::Action::Forward);
	for (int i = 0; i < 13; i++)
	{
		game.tick(1500);
	}
	check(Game::State::Lost == game.get_state(), "the player can lose");
}

/// The commands a move costs, over every free cell and direction of the default map
static void report_command_counts()
{
	std::size_t total = 0;
	std::size_t worst = 0;
	std::size_t moves = 0;
	for (int i = 0; i < 16 * 16 * 4 * 2; i++)
	{
		const int x = i / 8 % 16;
		const int y = i / 128;
		Game game;
		if (game.is_wall(x, y))
		{
			continue;
		}
		game.place_player(x, y, i / 2 % 4);
		const auto before = game.get_visible_objects();
		game.act((0 == i % 2) ? Game::Action::Forward : Game::Action::TurnRight);
		const auto after = game.get_visible_objects();

		std::set<std::uint16_t> changes;
		std::set_symmetric_difference(before.begin(), before.end(), after.begin(), after.end(), std::inserter(changes, changes.end()));
		if (!changes.empty())
		{
			total += changes.size();
			moves++;
			worst = std::max(worst, changes.size());
		}
	}
	std::cout << "Commands per move: average " << (static_cast<double>(total) / moves) << ", worst " << worst << std::endl;
}

/// "game_test x y direction" prints the visible containers for make_pool.py --show
int main(int argc, char **argv)
{
	if (4 == argc)
	{
		Game game;
		game.place_player(std::atoi(argv[1]), std::atoi(argv[2]), std::atoi(argv[3]));
		for (const auto id : game.get_visible_objects())
		{
			std::cout << id << ",";
		}
		return 0;
	}
	test_rules();
	report_command_counts();
	std::cout << (0 == failures ? "All tests passed" : "Tests failed") << std::endl;
	return failures;
}
