#include "TerminalKeyboard.hpp"

#ifndef _WIN32

#include <cctype>
#include <unistd.h>

TerminalKeyboard::TerminalKeyboard()
{
	// Changing the terminal from the background would suspend the game
	if ((tcgetpgrp(STDIN_FILENO) != getpgrp()) || (0 != tcgetattr(STDIN_FILENO, &savedSettings)))
	{
		return;
	}
	termios settings = savedSettings;
	settings.c_lflag &= ~static_cast<tcflag_t>(ICANON | ECHO);
	settings.c_cc[VMIN] = 0;
	settings.c_cc[VTIME] = 0;
	isActive = (0 == tcsetattr(STDIN_FILENO, TCSANOW, &settings));
}

TerminalKeyboard::~TerminalKeyboard()
{
	if (isActive)
	{
		tcsetattr(STDIN_FILENO, TCSANOW, &savedSettings);
	}
}

std::string TerminalKeyboard::read_keys(std::uint32_t elapsed_ms)
{
	std::string changes;
	char characters[64];
	const ssize_t length = isActive ? read(STDIN_FILENO, characters, sizeof(characters)) : 0;

	heldTime_ms += elapsed_ms;
	for (ssize_t i = 0; i < length; i++)
	{
		const char key = get_key(characters[i]);
		if (0 == key)
		{
			continue;
		}
		heldTime_ms = 0;
		if (key != heldKey)
		{
			if (0 != heldKey)
			{
				changes += static_cast<char>(std::tolower(heldKey));
			}
			changes += key;
			heldKey = key;
		}
	}
	if ((0 != heldKey) && (heldTime_ms >= RELEASE_TIME_MS))
	{
		changes += static_cast<char>(std::tolower(heldKey));
		heldKey = 0;
	}
	return changes;
}

char TerminalKeyboard::get_key(char character)
{
	static constexpr char ESCAPE = 0x1B;

	if (ESCAPE == character)
	{
		sequence = Sequence::Escape;
		return 0;
	}
	if ((Sequence::Escape == sequence) && (('[' == character) || ('O' == character)))
	{
		sequence = Sequence::Code;
		return 0;
	}
	if (Sequence::Code == sequence)
	{
		if ((character < '@') || (character > '~'))
		{
			return 0; // A parameter, the code ends with a letter
		}
		sequence = Sequence::None;
		switch (character)
		{
			case 'A':
				return 'W';
			case 'B':
				return 'S';
			case 'C':
				return 'D';
			case 'D':
				return 'A';
			default:
				return 0;
		}
	}
	sequence = Sequence::None;
	switch (character)
	{
		case 'w':
		case 'W':
			return 'W';
		case 'a':
		case 'A':
			return 'A';
		case 's':
		case 'S':
			return 'S';
		case 'd':
		case 'D':
			return 'D';
		case ' ':
			return 'F';
		default:
			return 0;
	}
}

#endif
