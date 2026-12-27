// The rules of the game and the level file, without ISOBUS
#pragma once

#include <array>
#include <cstddef>
#include <fstream>
#include <string>
#include <vector>

constexpr int COLUMNS = 12;
constexpr int ROWS = 11;
constexpr int CELLS = COLUMNS * ROWS;

enum class Direction
{
	Up,
	Right,
	Down,
	Left
};

struct Level
{
	enum class Ground : char
	{
		Grass, ///< Outside, nobody gets there
		Hedge,
		Floor,
		Target
	};
	std::array<Ground, CELLS> ground{};
	std::array<bool, CELLS> bales{};
	int tractor = -1;
};

inline int neighbour(int cell, Direction direction)
{
	constexpr int STEP[] = { -COLUMNS, 1, COLUMNS, -1 };
	return cell + STEP[static_cast<int>(direction)];
}

/// @brief Reads one level in the usual notation: # hedge, @ tractor, $ bale, . target, * bale on target, + tractor on target
/// @returns An empty string, or what is wrong with the level
inline std::string parse_level(const std::vector<std::string> &lines, Level &level)
{
	level = Level();
	std::size_t width = 0;
	for (const auto &line : lines)
	{
		width = line.size() > width ? line.size() : width;
	}
	if (lines.empty() || lines.size() > ROWS || width > COLUMNS)
	{
		return "larger than " + std::to_string(COLUMNS) + " x " + std::to_string(ROWS);
	}
	const int left = (COLUMNS - static_cast<int>(width)) / 2;
	const int top = (ROWS - static_cast<int>(lines.size())) / 2;
	int bales = 0, targets = 0;
	for (std::size_t y = 0; y < lines.size(); y++)
	{
		for (std::size_t x = 0; x < lines[y].size(); x++)
		{
			const int cell = (top + static_cast<int>(y)) * COLUMNS + left + static_cast<int>(x);
			const char c = lines[y][x];
			if (std::string("#@$.*+ ").find(c) == std::string::npos)
			{
				return std::string("unknown character ") + c;
			}
			if ('#' == c)
			{
				level.ground[cell] = Level::Ground::Hedge;
			}
			if ('.' == c || '*' == c || '+' == c)
			{
				level.ground[cell] = Level::Ground::Target;
				targets++;
			}
			if ('$' == c || '*' == c)
			{
				level.bales[cell] = true;
				bales++;
			}
			if ('@' == c || '+' == c)
			{
				if (level.tractor >= 0)
				{
					return "more than one tractor";
				}
				level.tractor = cell;
			}
		}
	}
	if (level.tractor < 0 || 0 == bales || bales != targets)
	{
		return "needs one tractor, and as many bales as targets";
	}

	// The floor is what the tractor could reach without bales. It must not reach the edge, so no step can leave the map
	std::array<bool, CELLS> seen{};
	std::vector<int> open{ level.tractor };
	seen[level.tractor] = true;
	while (!open.empty())
	{
		const int cell = open.back();
		open.pop_back();
		const int x = cell % COLUMNS, y = cell / COLUMNS;
		if (0 == x || COLUMNS - 1 == x || 0 == y || ROWS - 1 == y)
		{
			return "the hedge has a gap";
		}
		if (Level::Ground::Grass == level.ground[cell])
		{
			level.ground[cell] = Level::Ground::Floor;
		}
		for (const auto direction : { Direction::Up, Direction::Right, Direction::Down, Direction::Left })
		{
			const int next = neighbour(cell, direction);
			if (!seen[next] && Level::Ground::Hedge != level.ground[next])
			{
				seen[next] = true;
				open.push_back(next);
			}
		}
	}
	for (int cell = 0; cell < CELLS; cell++)
	{
		if (!seen[cell] && (level.bales[cell] || Level::Ground::Target == level.ground[cell]))
		{
			return "a bale or a target is out of reach";
		}
	}
	return "";
}

/// @brief Levels are separated by empty lines, lines starting with ; are comments
inline std::vector<Level> read_levels(const std::string &file, std::string &error)
{
	std::vector<Level> levels;
	std::ifstream in(file);
	if (!in)
	{
		error = "cannot open " + file;
		return levels;
	}
	std::vector<std::string> lines;
	bool more = true;
	while (more)
	{
		std::string line;
		more = static_cast<bool>(std::getline(in, line));
		while (!line.empty() && (' ' == line.back() || '\r' == line.back()))
		{
			line.pop_back();
		}
		if (!line.empty() && ';' == line[0])
		{
			continue;
		}
		if (!line.empty())
		{
			lines.push_back(line);
		}
		else if (!lines.empty())
		{
			Level level;
			const std::string problem = parse_level(lines, level);
			if (!problem.empty())
			{
				error = "level " + std::to_string(levels.size() + 1) + ": " + problem;
				return {};
			}
			levels.push_back(level);
			lines.clear();
		}
	}
	if (levels.empty())
	{
		error = "no levels in " + file;
	}
	return levels;
}

class Game
{
public:
	explicit Game(const Level &newLevel) :
	  level(newLevel), now{ newLevel.bales, newLevel.tractor, Direction::Up }
	{
	}

	/// @returns If the tractor moved. It turns even when it cannot move
	bool move(Direction direction)
	{
		if (won())
		{
			return false;
		}
		const State before = now;
		now.facing = direction;
		const int next = neighbour(now.tractor, direction);
		if (Level::Ground::Hedge == level.ground[next])
		{
			return false;
		}
		if (now.bales[next])
		{
			const int behind = neighbour(next, direction);
			if (Level::Ground::Hedge == level.ground[behind] || now.bales[behind])
			{
				return false;
			}
			now.bales[next] = false;
			now.bales[behind] = true;
		}
		now.tractor = next;
		history.push_back(before);
		return true;
	}

	void undo()
	{
		if (!history.empty())
		{
			now = history.back();
			history.pop_back();
		}
	}

	bool won() const
	{
		for (int cell = 0; cell < CELLS; cell++)
		{
			if (now.bales[cell] && Level::Ground::Target != level.ground[cell])
			{
				return false;
			}
		}
		return true;
	}

	int steps() const { return static_cast<int>(history.size()); }
	int tractor() const { return now.tractor; }
	Direction facing() const { return now.facing; }
	bool bale(int cell) const { return now.bales[cell]; }
	bool target(int cell) const { return Level::Ground::Target == level.ground[cell]; }

private:
	struct State
	{
		std::array<bool, CELLS> bales;
		int tractor;
		Direction facing;
	};
	Level level;
	State now;
	std::vector<State> history;
};
