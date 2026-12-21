#pragma once

#ifndef _WIN32

#include <cstdint>
#include <string>
#include <termios.h>

/// @brief Plays the game from the terminal on Linux and macOS
/// @details A terminal only repeats a held key and never tells its release, so a key counts as released when the repeat stops
class TerminalKeyboard
{
public:
	TerminalKeyboard();
	~TerminalKeyboard();
	TerminalKeyboard(const TerminalKeyboard &) = delete;
	TerminalKeyboard &operator=(const TerminalKeyboard &) = delete;

	/// @returns The keys changed since the last call: W, A, S, D or F to fire, in lower case when released
	std::string read_keys(std::uint32_t elapsed_ms);

private:
	enum class Sequence
	{
		None,
		Escape, ///< After ESC
		Code ///< After ESC [ or ESC O
	};

	static constexpr std::uint32_t RELEASE_TIME_MS = 150; ///< Longer than the time between two repeats, shorter than a repeated step

	/// @returns The key for the game, or 0
	char get_key(char character);

	termios savedSettings = {};
	bool isActive = false; ///< `false` if the input isn't a terminal, or the game runs in the background
	Sequence sequence = Sequence::None;
	char heldKey = 0;
	std::uint32_t heldTime_ms = 0; ///< Since the last repeat
};

#endif
