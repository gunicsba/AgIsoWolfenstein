#include "Game.hpp"

#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <set>
#include <string>
#include <vector>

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
	const auto view = game.get_view();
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
	check(3 == game.tick(2000), "the shot comes from the left");

	for (int i = 0; i < 3; i++)
	{
		game.act(Game::Action::TurnLeft);
	}
	check(is_drawn(game, SlotKind::Enemy, 2), "the enemy is seen two cells ahead");
	check(1 == game.get_enemies_in_view(), "the enemy is counted in the view");
	check(0 == game.tick(2000), "the shot comes from ahead");
	check(84 == game.get_health(), "both shots hurt");

	check(game.act(Game::Action::Fire), "a shot is fired");
	check(Game::State::Playing == game.get_state(), "one hit is not enough");
	game.act(Game::Action::Fire);
	check(Game::State::Won == game.get_state(), "two hits win");
	check(START_AMMO - 2 == game.get_ammo(), "each shot costs ammo");
	check(is_drawn(game, SlotKind::DeadEnemy, 2), "the dead enemy is drawn");

	const auto scarecrows = game.get_view();
	game.set_theme(Game::Theme::Snowballs);
	check(scarecrows != game.get_view(), "the theme changes the enemies");

	std::set<std::vector<std::uint16_t>> technicians;
	game.set_theme(Game::Theme::Wrenches);
	for (int i = 0; i < 200; i++)
	{
		game.act(Game::Action::NewGame);
		game.place_player(3, 1, 9); // Looks at the enemy
		technicians.insert(game.get_view());
	}
	check(NUMBER_OF_OVERALLS == static_cast<int>(technicians.size()), "the technicians come in every colour");

	game.act(Game::Action::NewGame);
	check((1 == game.get_enemies_alive()) && (100 == game.get_health()) && (3 == game.get_y()), "new game resets");
	game.act(Game::Action::Forward);
	game.act(Game::Action::Forward);
	for (int i = 0; i < 13; i++)
	{
		game.tick(2000);
	}
	check(Game::State::Lost == game.get_state(), "the player can lose");
	check(-1 == game.tick(2000), "nobody shoots after the game");
}

static void test_slanted_directions()
{
	Game game({ "######", "#..E.#", "#....#", "#....#", "#P...#", "######" });
	game.act(Game::Action::TurnRight);
	check(1 == game.get_direction(), "one press turns 30 degrees");
	game.act(Game::Action::Fire);
	game.act(Game::Action::Fire);
	check(Game::State::Won == game.get_state(), "a shot hits an enemy that is a little off");

	Game knight({ "######", "#....#", "#....#", "#....#", "#PE..#", "######" });
	knight.act(Game::Action::TurnRight);
	knight.act(Game::Action::Forward);
	check((2 == knight.get_x()) && (2 == knight.get_y()) && (Game::Step::Full == knight.get_last_step()), "a slanted step goes like a knight");
	knight.act(Game::Action::Back);
	check((1 == knight.get_x()) && (4 == knight.get_y()), "and back the same way");
	check(1 == knight.tick(2000), "the shot comes from the right");

	Game corridor({ "###", "#.#", "#.#", "#P#", "#E#", "###" });
	corridor.act(Game::Action::TurnRight);
	corridor.act(Game::Action::Forward);
	check((2 == corridor.get_y()) && (Game::Step::Short == corridor.get_last_step()), "a wall shortens a slanted step");

	Game hidden({ "####", "##E#", "#P##", "####" });
	hidden.act(Game::Action::TurnRight);
	hidden.act(Game::Action::Fire);
	hidden.act(Game::Action::Fire);
	hidden.act(Game::Action::TurnRight);
	hidden.act(Game::Action::Fire);
	hidden.act(Game::Action::Fire);
	check((Game::State::Playing == hidden.get_state()) && (-1 == hidden.tick(2000)), "nobody shoots between two corners");
}

/// In every place where the player sees an enemy, one of the directions has to hit it
static void test_every_enemy_can_be_hit()
{
	for (int cell = 0; cell < 9 * 9; cell++)
	{
		std::vector<std::string> map(11, std::string(11, '.'));
		map[5][5] = 'P';
		if (40 == cell)
		{
			continue;
		}
		map[1 + cell / 9][1 + cell % 9] = 'E';
		bool isHit = false;
		for (int direction = 0; direction < 12; direction++)
		{
			Game game(map);
			game.place_player(5, 5, direction);
			game.act(Game::Action::Fire);
			game.act(Game::Action::Fire);
			isHit = isHit || (Game::State::Won == game.get_state());
		}
		check(isHit, "an enemy can't be hit from any direction");
	}
}

static void test_supplies()
{
	Game game({ "######", "#PDFE#", "######" });
	for (int i = 0; i < 3; i++)
	{
		game.act(Game::Action::TurnRight);
	}
	game.act(Game::Action::Forward);
	check(!game.take_pickup_event(), "a drink stays if the health is full");
	game.tick(2000);
	check((92 == game.get_health()) && (2000 == game.get_play_time_ms()), "time passes");
	game.act(Game::Action::Back);
	game.act(Game::Action::Forward);
	check(!game.take_pickup_event(), "a drink stays above 90");
	game.tick(2000);
	game.act(Game::Action::Back);
	game.act(Game::Action::Forward);
	check(game.take_pickup_event() && (100 == game.get_health()), "a drink heals");
	game.act(Game::Action::Fire);
	game.act(Game::Action::Forward);
	check(game.take_pickup_event() && (START_AMMO - 1 + 15 == game.get_ammo()), "food refills the ammunition");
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
			for (int direction = 0; !game.is_wall(x, y) && (direction < 12); direction++)
			{
				game.place_player(x, y, direction);
				auto placeViews = game.get_step_views();
				placeViews.push_back(game.get_view());
				placeViews.push_back(game.get_turning_view());
				for (const auto &view : placeViews)
				{
					total += view.size();
					views++;
					largest = std::max(largest, view.size());
				}
			}
		}
	}
	check(largest <= static_cast<std::size_t>(POINTERS_PER_FRAME), "a view needs more pointers than a frame has");
	std::cout << "Drawings per view: average " << (static_cast<double>(total) / views) << ", largest " << largest << std::endl;
}

/// "game_test x y direction phase [theme]" prints the drawings in the view for make_pool.py --show.
/// Phase 0 is at rest, then come the views of a step, and the last one is halfway to the next direction.
int main(int argc, char **argv)
{
	if (argc >= 5)
	{
		Game game;
		game.place_player(std::atoi(argv[1]), std::atoi(argv[2]), std::atoi(argv[3]));
		game.set_theme(static_cast<Game::Theme>((6 == argc) ? std::atoi(argv[5]) : 0));
		auto views = game.get_step_views();
		views.insert(views.begin(), game.get_view());
		views.push_back(game.get_turning_view());
		for (const auto id : views.at(std::atoi(argv[4])))
		{
			std::cout << id << ",";
		}
		return 0;
	}
	check(START_ENEMIES == Game().get_enemies_alive(), "the bar graph has to fit the enemies on the map");
	test_rules();
	test_slanted_directions();
	test_every_enemy_can_be_hit();
	test_supplies();
	test_view_sizes();
	std::cout << (0 == failures ? "All tests passed" : "Tests failed") << std::endl;
	return failures;
}
