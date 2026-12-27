// Finds a shortest solution, to check the levels
#pragma once
#include "../game.hpp"

#include <algorithm>
#include <string>
#include <unordered_map>

/// @returns The steps as key codes (1 up, 2 right, 3 down, 4 left), empty if there is no solution or it needs over `limit` states
inline std::string solve(const Level &level, std::size_t limit)
{
	std::string start(1, static_cast<char>(level.tractor)); // the tractor, then the bales in order
	for (int cell = 0; cell < CELLS; cell++)
	{
		if (level.bales[cell])
		{
			start += static_cast<char>(cell);
		}
	}
	struct From
	{
		std::size_t parent;
		char step;
	};
	std::vector<std::string> states{ start };
	std::vector<From> from{ { 0, 0 } };
	std::unordered_map<std::string, bool> seen{ { start, true } };
	for (std::size_t i = 0; i < states.size() && states.size() < limit; i++)
	{
		const std::string state = states[i];
		if (std::all_of(state.begin() + 1, state.end(), [&](char c) { return Level::Ground::Target == level.ground[static_cast<unsigned char>(c)]; }))
		{
			std::string steps;
			for (std::size_t at = i; at != 0; at = from[at].parent)
			{
				steps.insert(steps.begin(), from[at].step);
			}
			return steps;
		}
		for (int d = 0; d < 4; d++)
		{
			const int next = neighbour(static_cast<unsigned char>(state[0]), static_cast<Direction>(d));
			if (Level::Ground::Hedge == level.ground[next])
			{
				continue;
			}
			std::string after = state;
			const auto bale = after.find(static_cast<char>(next), 1);
			if (bale != std::string::npos)
			{
				const int behind = neighbour(next, static_cast<Direction>(d));
				if (Level::Ground::Hedge == level.ground[behind] || after.find(static_cast<char>(behind), 1) != std::string::npos)
				{
					continue;
				}
				after[bale] = static_cast<char>(behind);
				std::sort(after.begin() + 1, after.end());
			}
			after[0] = static_cast<char>(next);
			if (seen.emplace(after, true).second)
			{
				states.push_back(after);
				from.push_back({ i, static_cast<char>('1' + d) });
			}
		}
	}
	return "";
}
