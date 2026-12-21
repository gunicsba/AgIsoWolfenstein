#pragma once

#ifdef _WIN32

#include <string>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

/// @brief A small window to choose the CAN adapter and to start and stop the game
/// @details The game runs as another process of this program, so every start begins with a new CAN stack
class ControlWindow
{
public:
	/// @brief Shows the window until it is closed
	/// @returns The exit code of the program
	int run();

	/// @returns The keys pressed in the window since the last call: W, A, S, D or F to fire, in lower case when released
	static std::string read_keys();

	/// @returns `true` once the window that started this process wants it to stop
	static bool is_stop_requested();

private:
	enum ControlID
	{
		AdapterList = 100,
		InterfaceEdit,
		AutoStartBox,
		StartButton,
		StopButton,
		StatusText,
		KeysText,
		LogText
	};

	static constexpr UINT TIMER_MS = 100;
	static constexpr ULONGLONG STOP_TIME_MS = 3000; ///< Then the game is ended by force
	static constexpr int MAX_LOG_LENGTH = 30000;
	static constexpr const char *SETTINGS_FILE = "settings.txt";

	static LRESULT CALLBACK on_message(HWND window, UINT message, WPARAM wParam, LPARAM lParam);

	int scale(int pixels) const;
	HWND add_control(const char *type, const char *text, DWORD style, int x, int y, int width, int height, int id);
	void create_controls();
	void on_command(int id, int notification);
	void on_timer();
	/// @returns `true` if the message was a key for the game
	bool send_key(const MSG &message);
	void release_keys();
	static char get_key(WPARAM virtualKey);

	void load_settings();
	void save_settings() const;
	std::string get_driver() const;
	std::string get_text(int id) const;
	void show_state(const std::string &status);

	void start_game();
	void stop_game();
	void close_game();
	void read_log();
	void add_to_log(const std::string &text);

	HWND window = nullptr;
	HFONT font = nullptr;
	HANDLE process = nullptr; ///< The game, or nullptr if it isn't running
	HANDLE keyPipe = nullptr; ///< Takes the keys to the game, which stops when this is closed
	HANDLE logPipe = nullptr;
	ULONGLONG stopTime_ms = 0; ///< When the game was asked to stop
};

#endif
