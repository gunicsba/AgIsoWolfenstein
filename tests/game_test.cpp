#include "Game.hpp"

#include <algorithm>
#include <cstdlib>
#include <iostream>

static int failures = 0;

static void check(bool condition, const char *what)
{
	if (!condition)
	{
		std::cout << "FAILED: " << what << std::endl;
		failures++;
	}
}

static bool is_drawn(const Game &game, SlotKind kind, int depth)
{
	const auto view = game.get_view(Game::Phase::Rest);
	for (const auto &slot : SLOTS[0])
	{
		if ((slot.kind == kind) && (slot.depth == depth) && (0 == slot.lateral))
		{
			return view.end() != std::find(view.begin(), view.end(), slot.objectID);
		}
	}
	return false;
}

static void test_rules()
{
	Game game({ "#####", "#E..#", "###.#", "###P#", "#####" });
	game.act(Game::Action::Forward);
	check(2 == game.get_y(), "forward moves one cell north");
	game.act(Game::Action::Forward);
	game.act(Game::Action::Forward);
	check(1 == game.get_y(), "a wall stops the player");
	check(3 == game.tick(1500), "the shot comes from the left");

	game.act(Game::Action::TurnLeft);
	game.act(Game::Action::TurnLeft);
	check(is_drawn(game, SlotKind::Enemy, 2), "the enemy is seen two cells ahead");
	check(0 == game.tick(1500), "the shot comes from ahead");
	check(84 == game.get_health(), "both shots hurt");

	check(game.act(Game::Action::Fire), "a shot is fired");
	check(Game::State::Playing == game.get_state(), "one hit is not enough");
	game.act(Game::Action::Fire);
	check(Game::State::Won == game.get_state(), "two hits win");
	check(START_AMMO - 2 == game.get_ammo(), "each shot costs ammo");
	check(is_drawn(game, SlotKind::DeadEnemy, 2), "the dead enemy is drawn");

	const auto scarecrows = game.get_view(Game::Phase::Rest);
	game.set_theme(Game::Theme::Snowballs);
	check(scarecrows != game.get_view(Game::Phase::Rest), "the theme changes the enemies");

	game.act(Game::Action::NewGame);
	check((1 == game.get_enemies_alive()) && (100 == game.get_health()) && (3 == game.get_y()), "new game resets");
	game.act(Game::Action::Forward);
	game.act(Game::Action::Forward);
	for (int i = 0; i < 13; i++)
	{
		game.tick(1500);
	}
	check(Game::State::Lost == game.get_state(), "the player can lose");
	check(-1 == game.tick(1500), "nobody shoots after the game");
}

static void test_diagonals()
{
	Game game({ "#####", "#..E#", "#...#", "#P..#", "#####" });
	game.act(Game::Action::TurnRight);
	check(1 == game.get_direction(), "one press turns 45 degrees");
	check(0 == game.tick(1500), "enemies shoot diagonally");
	game.act(Game::Action::Fire);
	game.act(Game::Action::Forward);
	check((2 == game.get_x()) && (2 == game.get_y()), "forward walks diagonally");
	game.act(Game::Action::Fire);
	check(Game::State::Won == game.get_state(), "the player shoots diagonally");

	Game corner({ "####", "##E#", "#P##", "####" });
	corner.act(Game::Action::TurnRight);
	check(-1 == corner.tick(1500), "nobody shoots between two corners");
	corner.act(Game::Action::Fire);
	check(Game::State::Playing == corner.get_state(), "nor does the player");
}

/// Every view has to fit in the pointers of a frame
static void test_view_sizes()
{
	std::size_t total = 0;
	std::size_t largest = 0;
	std::size_t views = 0;
	Game game;
	for (int y = 0; y < 25; y++)
	{
		for (int x = 0; x < 24; x++)
		{
			for (int i = 0; !game.is_wall(x, y) && (i < 8 * 4); i++)
			{
				game.place_player(x, y, i / 4);
				const auto size = game.get_view(static_cast<Game::Phase>(i % 4)).size();
				total += size;
				views++;
				largest = std::max(largest, size);
			}
		}
	}
	check(largest <= static_cast<std::size_t>(POINTERS_PER_FRAME), "a view needs more pointers than a frame has");
	std::cout << "Drawings per view: average " << (static_cast<double>(total) / views) << ", largest " << largest << std::endl;
}

/// "game_test x y direction phase [snow]" prints the drawings in the view for make_pool.py --show
int main(int argc, char **argv)
{
	if (argc >= 5)
	{
		Game game;
		game.place_player(std::atoi(argv[1]), std::atoi(argv[2]), std::atoi(argv[3]));
		game.set_theme((6 == argc) ? Game::Theme::Snowballs : Game::Theme::Scarecrows);
		for (const auto id : game.get_view(static_cast<Game::Phase>(std::atoi(argv[4]))))
		{
			std::cout << id << ",";
		}
		return 0;
	}
	test_rules();
	test_diagonals();
	test_view_sizes();
	std::cout << (0 == failures ? "All tests passed" : "Tests failed") << std::endl;
	return failures;
}
