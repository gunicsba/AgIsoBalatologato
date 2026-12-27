// Draws the object pool when the program starts, from the levels it has read. No pictures, only shapes.
// The map of a level is one container, and an Object Pointer shows the current one. Above it every cell has an
// Object Pointer for the tractor or a bale, so a step is at most three commands.
#pragma once

#include "game.hpp"

#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace pool
{
	constexpr int MASK_SIZE = 480;
	constexpr int KEY_SIZE = 60;
	constexpr int CELL = 40;
	constexpr int HEADER = MASK_SIZE - ROWS * CELL;

	enum : std::uint16_t
	{
		WORKING_SET = 0,
		MAIN_MASK = 1000,
		KEY_MASK = 2000,
		MAP = 3000,
		LEVEL_NUMBER = 3001,
		STEPS = 3002,
		BANNER = 3003,
		FIRST_CELL = 4000,
		FIRST_KEY = 4999, ///< Plus the key code
		FIRST_TRACTOR = 6000, ///< Plus the direction
		BALE = 6004,
		BALE_ON_TARGET = 6005,
		HEDGE_CELL = 6006,
		FLOOR_CELL = 6007,
		TARGET_CELL = 6008,
		BANNER_BOX = 6009,
		FIRST_MAP = 7000,
		FIRST_OTHER = 30000,
		NOTHING = 0xFFFF
	};
	enum : std::uint8_t
	{
		KEY_UP = 1, ///< Then right, down and left, as in Direction
		KEY_LEFT = 4,
		KEY_UNDO,
		KEY_RESTART,
		KEY_NEXT,
		KEY_PREVIOUS
	};

	/// @brief Colour of the 6 x 6 x 6 cube in the standard palette, each part 0 to 5
	constexpr std::uint8_t rgb(int r, int g, int b)
	{
		return static_cast<std::uint8_t>(16 + r * 36 + g * 6 + b);
	}
	constexpr std::uint8_t BLACK = 0, WHITE = 1;
	constexpr std::uint8_t GRASS = rgb(2, 4, 1), HEDGE = rgb(0, 2, 0), LEAVES = rgb(1, 3, 0), STUBBLE = rgb(5, 4, 2), STUBBLE_ROW = rgb(4, 3, 1);
	constexpr std::uint8_t STRAW = rgb(5, 5, 1), STRAW_DARK = rgb(3, 2, 0), WRAP = rgb(3, 5, 2), WRAP_DARK = rgb(0, 3, 0);
	constexpr std::uint8_t RED = rgb(4, 0, 0), GLASS = rgb(3, 5, 5), GREY = rgb(2, 2, 2), KEY_COLOUR = rgb(4, 4, 3), HEADER_COLOUR = rgb(0, 2, 0);

	struct Child
	{
		std::uint16_t id;
		int x;
		int y;
	};
	using Children = std::vector<Child>;

	class Writer
	{
	public:
		std::vector<std::uint8_t> bytes;

		void u8(int value) { bytes.push_back(static_cast<std::uint8_t>(value)); }
		void u16(int value)
		{
			u8(value & 0xFF);
			u8((value >> 8) & 0xFF);
		}
		void u32(std::uint32_t value)
		{
			u16(static_cast<int>(value & 0xFFFF));
			u16(static_cast<int>(value >> 16));
		}
		void children(const Children &items)
		{
			for (const auto &item : items)
			{
				u16(item.id);
				u16(item.x);
				u16(item.y);
			}
		}

		// Equal shapes are written once
		std::uint16_t line(int colour, int width)
		{
			return shared({ 24, colour, width }, [&] { u8(24); u8(colour); u8(width); u16(0xFFFF); u8(0); });
		}
		std::uint16_t fill(int colour)
		{
			return shared({ 25, colour }, [&] { u8(25); u8(2); u8(colour); u16(NOTHING); u8(0); });
		}
		std::uint16_t font(int colour, int size)
		{
			return shared({ 23, colour, size }, [&] { u8(23); u8(colour); u8(size); u8(0); u8(0); u8(0); });
		}
		std::uint16_t rectangle(int w, int h, int colour, int border)
		{
			const auto lineId = line(border, 1);
			const auto fillId = fill(colour);
			return shared({ 14, w, h, colour, border }, [&] { u8(14); u16(lineId); u16(w); u16(h); u8(0); u16(fillId); u8(0); });
		}
		std::uint16_t rectangle(int w, int h, int colour) { return rectangle(w, h, colour, colour); }
		std::uint16_t ellipse(int w, int h, int colour, int border, int width = 1)
		{
			const auto lineId = line(border, width);
			const auto fillId = fill(colour);
			return shared({ 15, w, h, colour, border, width }, [&] { u8(15); u16(lineId); u16(w); u16(h); u8(0); u8(0); u8(0); u16(fillId); u8(0); });
		}
		std::uint16_t polygon(int w, int h, const std::vector<std::pair<int, int>> &points, int colour)
		{
			const auto lineId = line(colour, 1);
			const auto fillId = fill(colour);
			const auto id = begin();
			u8(16); u16(w); u16(h); u16(lineId); u16(fillId); u8(0); u8(static_cast<int>(points.size())); u8(0);
			for (const auto &point : points)
			{
				u16(point.first);
				u16(point.second);
			}
			return id;
		}
		/// @param justification 0 left, 1 middle, 2 right
		std::uint16_t text(int w, int h, const std::string &latin1, int colour, int size, int justification)
		{
			const auto fontId = font(colour, size);
			const auto id = begin();
			u8(11); u16(w); u16(h); u8(WHITE); u16(fontId); u8(1); u16(NOTHING); u8(justification | 4); u16(static_cast<int>(latin1.size()));
			bytes.insert(bytes.end(), latin1.begin(), latin1.end());
			u8(0);
			return id;
		}
		void number(std::uint16_t id, int w, int h, std::uint32_t value, int colour, int size, int justification)
		{
			const auto fontId = font(colour, size);
			begin(id);
			u8(12); u16(w); u16(h); u8(WHITE); u16(fontId); u8(1); u16(NOTHING); u32(value); u32(0); u32(0x3F800000); // scale 1.0
			u8(0); u8(0); u8(justification | 4); u8(0);
		}
		void container(std::uint16_t id, int w, int h, const Children &items)
		{
			begin(id);
			u8(3); u16(w); u16(h); u8(0); u8(static_cast<int>(items.size())); u8(0);
			children(items);
		}
		void pointer(std::uint16_t id, std::uint16_t value)
		{
			begin(id);
			u8(27); u16(value); // the only object here without a macro count
		}
		void key(std::uint8_t code, const Children &items)
		{
			begin(static_cast<std::uint16_t>(FIRST_KEY + code));
			u8(5); u8(KEY_COLOUR); u8(code); u8(static_cast<int>(items.size())); u8(0);
			children(items);
		}
		void begin(std::uint16_t id) { u16(id); }

	private:
		std::uint16_t begin()
		{
			begin(nextId);
			return nextId++;
		}
		template<typename Write>
		std::uint16_t shared(const std::vector<int> &look, Write write)
		{
			const auto found = known.find(look);
			if (found != known.end())
			{
				return found->second;
			}
			const auto id = begin();
			write();
			known[look] = id;
			return id;
		}

		std::map<std::vector<int>, std::uint16_t> known;
		std::uint16_t nextId = FIRST_OTHER;
	};

	inline void draw_tractor(Writer &out, Direction direction)
	{
		struct Part
		{
			int x, y, w, h;
			std::uint8_t colour;
		};
		// Seen from above, facing up
		const Part parts[] = {
			{ 11, 9, 18, 3, GREY }, // front axle
			{ 7, 5, 6, 11, BLACK }, { 27, 5, 6, 11, BLACK }, // front wheels
			{ 8, 27, 24, 4, GREY }, // rear axle
			{ 3, 20, 8, 17, BLACK }, { 29, 20, 8, 17, BLACK }, // rear wheels
			{ 14, 2, 12, 20, RED }, // bonnet
			{ 18, 4, 4, 12, rgb(5, 2, 1) },
			{ 12, 18, 16, 18, RED }, // cab
			{ 14, 21, 12, 11, GLASS }
		};
		Children items;
		for (const auto &p : parts)
		{
			const bool sideways = Direction::Right == direction || Direction::Left == direction;
			const int w = sideways ? p.h : p.w, h = sideways ? p.w : p.h;
			int x = p.x, y = p.y;
			if (Direction::Right == direction)
			{
				x = CELL - p.y - p.h;
				y = p.x;
			}
			else if (Direction::Down == direction)
			{
				x = CELL - p.x - p.w;
				y = CELL - p.y - p.h;
			}
			else if (Direction::Left == direction)
			{
				x = p.y;
				y = CELL - p.x - p.w;
			}
			items.push_back({ out.rectangle(w, h, p.colour), x, y });
		}
		out.container(static_cast<std::uint16_t>(FIRST_TRACTOR + static_cast<int>(direction)), CELL, CELL, items);
	}

	inline void draw_bale(Writer &out, std::uint16_t id, int colour, int dark)
	{
		const Children items = { { out.ellipse(36, 36, colour, dark, 2), 2, 2 },
			                       { out.ellipse(24, 24, colour, dark, 2), 8, 8 },
			                       { out.ellipse(12, 12, colour, dark, 2), 14, 14 } };
		out.container(id, CELL, CELL, items);
	}

	/// @brief An arrow of 40 x 40
	inline std::uint16_t draw_arrow(Writer &out, Direction direction)
	{
		std::vector<std::pair<int, int>> points = { { 20, 2 }, { 37, 20 }, { 26, 20 }, { 26, 37 }, { 14, 37 }, { 14, 20 }, { 3, 20 } };
		for (auto &p : points)
		{
			for (int turn = 0; turn < static_cast<int>(direction); turn++)
			{
				p = { CELL - p.second, p.first };
			}
		}
		return out.polygon(CELL, CELL, points, HEDGE);
	}

	/// @brief The texts are ISO 8859-1, which every VT has
	inline std::vector<std::uint8_t> build(const std::vector<Level> &levels)
	{
		enum FontSize
		{
			F8x12 = 2,
			F12x16 = 3,
			F16x24 = 5
		};
		Writer out;

		// The working set comes first in the pool
		out.begin(WORKING_SET);
		out.u8(0); out.u8(STUBBLE); out.u8(1); out.u16(MAIN_MASK); out.u8(1); out.u8(0); out.u8(1);
		out.children({ { BALE, 10, 10 } });
		out.u8('h'); out.u8('u');

		for (int direction = 0; direction < 4; direction++)
		{
			draw_tractor(out, static_cast<Direction>(direction));
		}
		draw_bale(out, BALE, STRAW, STRAW_DARK);
		draw_bale(out, BALE_ON_TARGET, WRAP, WRAP_DARK);

		const auto bush = out.ellipse(16, 16, LEAVES, LEAVES);
		out.container(HEDGE_CELL, CELL, CELL, { { out.rectangle(CELL, CELL, HEDGE), 0, 0 }, { bush, 3, 3 }, { bush, 21, 9 }, { bush, 8, 22 } });
		const auto field = out.rectangle(CELL, CELL, STUBBLE);
		const auto row = out.rectangle(CELL, 2, STUBBLE_ROW);
		out.container(FLOOR_CELL, CELL, CELL, { { field, 0, 0 }, { row, 0, 9 }, { row, 0, 29 } });
		out.container(TARGET_CELL, CELL, CELL, { { field, 0, 0 }, { out.rectangle(32, 32, WHITE, RED), 4, 4 }, { out.rectangle(26, 26, STUBBLE, RED), 7, 7 }, { out.ellipse(10, 10, RED, RED), 15, 15 } });

		for (std::size_t i = 0; i < levels.size(); i++)
		{
			Children cells;
			for (int cell = 0; cell < CELLS; cell++)
			{
				const auto ground = levels[i].ground[cell];
				if (Level::Ground::Grass != ground)
				{
					const std::uint16_t id = Level::Ground::Hedge == ground ? HEDGE_CELL : (Level::Ground::Floor == ground ? FLOOR_CELL : TARGET_CELL);
					cells.push_back({ id, cell % COLUMNS * CELL, cell / COLUMNS * CELL });
				}
			}
			out.container(static_cast<std::uint16_t>(FIRST_MAP + i), MASK_SIZE, ROWS * CELL, cells);
		}

		const auto done = out.text(280, 36, "K\xC9SZ!", WHITE, F16x24, 1);
		const auto press = out.text(280, 24, "Tov\xE1" "bb: k\xF6vetkez\xF6 p\xE1lya", WHITE, F8x12, 1);
		out.container(BANNER_BOX, 300, 80, { { out.rectangle(300, 80, HEADER_COLOUR, WHITE), 0, 0 }, { done, 10, 8 }, { press, 10, 46 } });

		out.pointer(MAP, NOTHING);
		out.pointer(BANNER, NOTHING);
		out.number(LEVEL_NUMBER, 32, HEADER, 1, WHITE, F12x16, 2);
		out.number(STEPS, 60, HEADER, 0, WHITE, F12x16, 2);
		Children items = { { out.rectangle(MASK_SIZE, HEADER, HEADER_COLOUR), 0, 0 },
			                 { out.text(200, HEADER, "B\xE1latologat\xF3", WHITE, F12x16, 0), 8, 0 },
			                 { out.text(66, HEADER, "P\xE1lya", WHITE, F12x16, 0), 196, 0 },
			                 { LEVEL_NUMBER, 262, 0 },
			                 { out.text(44, HEADER, "/" + std::to_string(levels.size()), WHITE, F12x16, 0), 296, 0 },
			                 { out.text(76, HEADER, "L\xE9p\xE9s", WHITE, F12x16, 0), 342, 0 },
			                 { STEPS, 412, 0 },
			                 { MAP, 0, HEADER } };
		for (int cell = 0; cell < CELLS; cell++)
		{
			const auto id = static_cast<std::uint16_t>(FIRST_CELL + cell);
			out.pointer(id, NOTHING);
			items.push_back({ id, cell % COLUMNS * CELL, HEADER + cell / COLUMNS * CELL });
		}
		items.push_back({ BANNER, 90, 398 }); // below all but the tallest maps

		for (int direction = 0; direction < 4; direction++)
		{
			out.key(static_cast<std::uint8_t>(KEY_UP + direction), { { draw_arrow(out, static_cast<Direction>(direction)), 10, 10 } });
		}
		const std::pair<std::uint8_t, const char *> textKeys[] = { { KEY_UNDO, "VISSZA" }, { KEY_RESTART, "\xDAJRA" }, { KEY_NEXT, "TOV\xC1" "BB" }, { KEY_PREVIOUS, "EL\xD6Z\xD6" } };
		for (const auto &key : textKeys)
		{
			out.key(key.first, { { out.text(KEY_SIZE, KEY_SIZE, key.second, BLACK, F8x12, 1), 0, 0 } });
		}
		out.begin(KEY_MASK);
		out.u8(4); out.u8(GRASS); out.u8(KEY_PREVIOUS); out.u8(0);
		for (int code = KEY_UP; code <= KEY_PREVIOUS; code++)
		{
			out.u16(FIRST_KEY + code);
		}
		out.begin(MAIN_MASK);
		out.u8(1); out.u8(GRASS); out.u16(KEY_MASK); out.u8(static_cast<int>(items.size())); out.u8(0);
		out.children(items);
		return out.bytes;
	}

	/// @brief The VT stores the pool under this label, so another level file or drawing needs another one
	inline std::string label(const std::vector<std::uint8_t> &bytes)
	{
		std::uint32_t hash = 2166136261U;
		for (const auto byte : bytes)
		{
			hash = (hash ^ byte) * 16777619U;
		}
		std::string text = "B";
		for (int i = 0; i < 6; i++, hash >>= 4)
		{
			text += "0123456789ABCDEF"[hash & 0xF];
		}
		return text;
	}
}
