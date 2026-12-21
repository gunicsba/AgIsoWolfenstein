#include "KeyLights.hpp"

KeyLights::KeyLights(std::shared_ptr<isobus::VirtualTerminalClient> client) :
  vt(client)
{
}

void KeyLights::set_pressed(std::uint16_t keyID, bool isPressed)
{
	if ((keyID >= FIRST_KEY) && (keyID < FIRST_KEY + NUMBER_OF_KEYS))
	{
		Light &light = lights[keyID - FIRST_KEY];
		if (isPressed)
		{
			light.isRequested = true;
		}
		light.isPressed = isPressed;
	}
}

void KeyLights::update(std::uint32_t elapsed_ms)
{
	for (std::size_t i = 0; i < lights.size(); i++)
	{
		Light &light = lights[i];
		const bool isRequested = light.isRequested.exchange(false);

		light.time_ms += elapsed_ms;
		if (isRequested)
		{
			light.time_ms = 0;
		}
		if (!light.isOn && isRequested)
		{
			light.isOn = true;
			send(i);
		}
		else if (light.isOn && !light.isPressed && (light.time_ms >= MIN_TIME_MS))
		{
			light.isOn = false;
			send(i);
		}
	}
}

void KeyLights::reset()
{
	for (std::size_t i = 0; i < lights.size(); i++)
	{
		lights[i].isPressed = false;
		lights[i].isRequested = false;
		lights[i].isOn = false;
		send(i);
	}
}

void KeyLights::send(std::size_t index)
{
	vt->send_change_background_colour(static_cast<std::uint16_t>(FIRST_KEY + index), lights[index].isOn ? PRESSED_KEY_COLOUR : KEY_COLOUR);
}
