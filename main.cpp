// Bale pusher: a warehouse puzzle on the Virtual Terminal, with a tractor and bales.
// For a virtual or a test bus only, not for a tractor.
#include "pool.hpp"

#include "isobus/hardware_integration/can_hardware_interface.hpp"
#include "isobus/hardware_integration/proemion_canlink_interface.hpp"
#include "isobus/isobus/can_network_manager.hpp"
#include "isobus/isobus/can_stack_logger.hpp"
#include "isobus/isobus/isobus_virtual_terminal_client.hpp"

#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <conio.h>
#include <windows.h>
#endif

namespace
{
	using KeyEvent = isobus::VirtualTerminalClient::VTKeyEvent;
	using KeyActivation = isobus::VirtualTerminalClient::KeyActivationCode;

	std::atomic<bool> running{ true };
	std::mutex eventMutex;
	std::vector<KeyEvent> events;

	class WarningLogger : public isobus::CANStackLogger
	{
	public:
		void sink_CAN_stack_log(LoggingLevel, const std::string &text) override { std::printf("[stack] %s\n", text.c_str()); }
	};

	class Player
	{
	public:
		Player(std::shared_ptr<isobus::VirtualTerminalClient> client, const std::vector<Level> &allLevels) :
		  vt(client), levels(allLevels), game(levels[0])
		{
		}

		void press(std::uint8_t key)
		{
			if (key >= pool::KEY_UP && key <= pool::KEY_LEFT)
			{
				if (game.move(static_cast<Direction>(key - pool::KEY_UP)) && game.won())
				{
					std::printf("%d. palya kesz, %d lepes\n", static_cast<int>(current) + 1, game.steps());
					vt->send_control_audio_signal(3, 1047, 120, 60);
				}
			}
			else if (pool::KEY_UNDO == key)
			{
				game.undo();
			}
			else if (pool::KEY_RESTART == key)
			{
				open(current);
			}
			else if (pool::KEY_NEXT == key)
			{
				open((current + 1) % levels.size());
			}
			else if (pool::KEY_PREVIOUS == key)
			{
				open((current + levels.size() - 1) % levels.size());
			}
		}

		/// @brief The VT has loaded the pool anew, with every pointer empty
		void connected() { shown.clear(); }

		/// @brief Sends what is different on the VT
		void show()
		{
			using namespace pool;
			show(MAP, static_cast<std::uint32_t>(FIRST_MAP + current), NOTHING);
			for (int cell = 0; cell < CELLS; cell++)
			{
				std::uint16_t object = NOTHING;
				if (game.tractor() == cell)
				{
					object = static_cast<std::uint16_t>(FIRST_TRACTOR + static_cast<int>(game.facing()));
				}
				else if (game.bale(cell))
				{
					object = game.target(cell) ? BALE_ON_TARGET : BALE;
				}
				show(static_cast<std::uint16_t>(FIRST_CELL + cell), object, NOTHING);
			}
			show(BANNER, game.won() ? BANNER_BOX : NOTHING, NOTHING);
			show(LEVEL_NUMBER, static_cast<std::uint32_t>(current + 1), 1);
			show(STEPS, static_cast<std::uint32_t>(game.steps()), 0);
		}

	private:
		void open(std::size_t level)
		{
			current = level;
			game = Game(levels[level]);
		}

		void show(std::uint16_t object, std::uint32_t value, std::uint32_t inPool)
		{
			const auto found = shown.emplace(object, inPool).first;
			if (found->second != value && vt->send_change_numeric_value(object, value))
			{
				found->second = value;
			}
		}

		std::shared_ptr<isobus::VirtualTerminalClient> vt;
		const std::vector<Level> &levels;
		std::size_t current = 0;
		Game game;
		std::map<std::uint16_t, std::uint32_t> shown; ///< What the VT has
	};

	void on_key(const KeyEvent &event)
	{
		const std::lock_guard<std::mutex> lock(eventMutex);
		events.push_back(event);
	}

	void prepare_console()
	{
#ifdef _WIN32
		// A click into the console starts a selection and stops the program at its next output
		const HANDLE input = GetStdHandle(STD_INPUT_HANDLE);
		DWORD mode = 0;
		if (GetConsoleMode(input, &mode))
		{
			SetConsoleMode(input, (mode & ~static_cast<DWORD>(ENABLE_QUICK_EDIT_MODE)) | ENABLE_EXTENDED_FLAGS);
		}
#endif
		std::setvbuf(stdout, nullptr, _IONBF, 0);
	}

	/// @returns The key code for a key pressed in the console, or 0
	std::uint8_t console_key()
	{
#ifdef _WIN32
		if (_kbhit())
		{
			const int key = _getch();
			if (0 == key || 0xE0 == key)
			{
				switch (_getch())
				{
					case 72:
						return pool::KEY_UP;
					case 77:
						return pool::KEY_UP + 1;
					case 80:
						return pool::KEY_UP + 2;
					case 75:
						return pool::KEY_LEFT;
				}
				return 0;
			}
			switch (key)
			{
				case 3: // Ctrl+C
					running = false;
					return 0;
				case 8: // Backspace
					return pool::KEY_UNDO;
				case 'r':
					return pool::KEY_RESTART;
				case 'n':
				case 13:
					return pool::KEY_NEXT;
				case 'p':
					return pool::KEY_PREVIOUS;
			}
		}
#endif
		return 0;
	}
}

int main(int argc, char **argv)
{
	std::string address = "127.0.0.1:30004";
	std::string levelFile = (std::filesystem::absolute(argv[0]).parent_path() / "levels.txt").string();
	std::string poolFile;
	for (int i = 1; i < argc; i++)
	{
		const std::string option = argv[i];
		if (i + 1 < argc && "--interface" == option)
		{
			address = argv[++i];
		}
		else if (i + 1 < argc && "--levels" == option)
		{
			levelFile = argv[++i];
		}
		else if (i + 1 < argc && "--save-pool" == option)
		{
			poolFile = argv[++i];
		}
		else
		{
			std::printf("Balatologato [--interface 127.0.0.1:30004] [--levels levels.txt] [--save-pool file.iop]\n");
			return 2;
		}
	}
	prepare_console();
	std::signal(SIGINT, [](int) { running = false; });

	std::string error;
	const std::vector<Level> levels = read_levels(levelFile, error);
	if (levels.empty())
	{
		std::printf("Hibas palyak / bad levels: %s\n", error.c_str());
		return 1;
	}
	const std::vector<std::uint8_t> objectPool = pool::build(levels);
	std::printf("%d palya, %d bajt\n", static_cast<int>(levels.size()), static_cast<int>(objectPool.size()));
	if (!poolFile.empty())
	{
		std::ofstream(poolFile, std::ios::binary).write(reinterpret_cast<const char *>(objectPool.data()), static_cast<std::streamsize>(objectPool.size()));
		return 0;
	}

	static WarningLogger logger;
	isobus::CANStackLogger::set_can_stack_logger_sink(&logger);
	isobus::CANStackLogger::set_log_level(isobus::CANStackLogger::LoggingLevel::Warning);
	auto driver = std::make_shared<isobus::ProemionCANLinkInterface>(address);
	isobus::CANHardwareInterface::set_number_of_can_channels(1);
	isobus::CANHardwareInterface::assign_can_channel_frame_handler(0, driver);
	if (!isobus::CANHardwareInterface::start() || !driver->get_is_valid())
	{
		std::printf("Nincs kapcsolat, fut a hub? / No connection, is the hub running? %s\n", address.c_str());
		return 1;
	}

	isobus::NAME name(0);
	name.set_arbitrary_address_capable(true);
	name.set_industry_group(2);
	name.set_function_code(static_cast<std::uint8_t>(isobus::NAME::Function::OperatorControlsMachineSpecific));
	name.set_identity_number(1981);
	name.set_manufacturer_code(1407);
	const std::vector<isobus::NAMEFilter> filter = { isobus::NAMEFilter(isobus::NAME::NAMEParameters::FunctionCode, static_cast<std::uint8_t>(isobus::NAME::Function::VirtualTerminal)) };
	auto ecu = isobus::CANNetworkManager::CANNetwork.create_internal_control_function(name, 0);
	auto terminal = isobus::CANNetworkManager::CANNetwork.create_partnered_control_function(0, filter);
	auto vt = std::make_shared<isobus::VirtualTerminalClient>(terminal, ecu);
	vt->set_object_pool(0, &objectPool, pool::label(objectPool));
	vt->set_object_pool_scaling(0, pool::MASK_SIZE, pool::KEY_SIZE);
	vt->get_vt_soft_key_event_dispatcher().add_listener(on_key);
	vt->initialize(false);
	std::printf("Balatologato, %s\nNyilak: tolas, Backspace: vissza, R: ujra, N/P: kovetkezo/elozo palya, Ctrl+C: kilepes\n", address.c_str());

	Player player(vt, levels);
	bool connected = false;
	while (running)
	{
		std::this_thread::sleep_for(std::chrono::milliseconds(2));
		vt->update();
		if (vt->get_is_connected() != connected)
		{
			connected = !connected;
			std::printf(connected ? "Terminal csatlakozva / connected\n" : "Nincs terminal / terminal lost\n");
			player.connected();
		}
		std::vector<KeyEvent> received;
		{
			const std::lock_guard<std::mutex> lock(eventMutex);
			received.swap(events);
		}
		const std::uint8_t typed = console_key();
		if (connected)
		{
			for (const auto &event : received)
			{
				const bool repeats = KeyActivation::ButtonStillHeld == event.keyEvent && event.keyNumber <= pool::KEY_UNDO;
				if (repeats || KeyActivation::ButtonPressedOrLatched == event.keyEvent)
				{
					player.press(event.keyNumber);
				}
			}
			if (0 != typed)
			{
				player.press(typed);
			}
			player.show();
		}
	}
	vt->terminate();
	isobus::CANHardwareInterface::stop();
	std::_Exit(0); // does not wait for the stack's threads
}
