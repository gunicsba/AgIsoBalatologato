// game_test <levels.txt>: checks the rules, and prints a shortest solution of every level
#include "solver.hpp"

#include <cstdio>

static int failures = 0;
static void check(const char *name, bool good)
{
	failures += !good;
	std::printf("%s %s\n", good ? "OK    " : "FAILED", name);
}

int main(int argc, char **argv)
{
	Level level;
	check("a level", parse_level({ "######", "#@$ .#", "######" }, level).empty());
	Game game(level);
	check("a hedge stops the tractor", !game.move(Direction::Up) && 0 == game.steps() && Direction::Up == game.facing());
	const int start = game.tractor();
	check("a push", game.move(Direction::Right) && game.bale(start + 2) && !game.bale(start + 1) && !game.won());
	game.undo();
	check("undo", game.tractor() == start && game.bale(start + 1) && 0 == game.steps());
	game.undo();
	check("undo at the start does nothing", game.tractor() == start);
	check("won", game.move(Direction::Right) && game.move(Direction::Right) && game.won() && !game.move(Direction::Left));
	parse_level({ "#######", "#@$$..#", "#######" }, level);
	check("two bales are too heavy", !Game(level).move(Direction::Right));
	parse_level({ "#####", "#.@$#", "#####" }, level);
	check("a bale stops at the hedge", !Game(level).move(Direction::Right));
	check("a gap is refused", !parse_level({ "######", "#@$ . ", "######" }, level).empty());
	check("a missing target is refused", !parse_level({ "#####", "#@$ #", "#####" }, level).empty());
	check("too wide is refused", !parse_level({ "#############" }, level).empty());

	std::string error;
	const auto levels = read_levels(argc > 1 ? argv[1] : "levels.txt", error);
	check(("the level file " + error).c_str(), !levels.empty());
	for (std::size_t i = 0; i < levels.size(); i++)
	{
		const std::string steps = solve(levels[i], 3000000);
		Game play(levels[i]);
		for (const char step : steps)
		{
			play.move(static_cast<Direction>(step - '1'));
		}
		check(("level " + std::to_string(i + 1) + ", " + std::to_string(steps.size()) + " steps: " + steps).c_str(), !steps.empty() && play.won());
	}
	return failures ? 1 : 0;
}
