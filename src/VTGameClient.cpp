#include "VTGameClient.hpp"
#include "ObjectIDs.hpp"

#include <algorithm>

using isobus::VirtualTerminalClient;

VTGameClient::VTGameClient(std::shared_ptr<VirtualTerminalClient> client) :
  vt(client)
{
	vt->get_vt_soft_key_event_dispatcher().add_listener([this](const VirtualTerminalClient::VTKeyEvent &event) { on_key(event); });
	vt->get_auxiliary_function_event_dispatcher().add_listener([this](const VirtualTerminalClient::AuxiliaryFunctionEvent &event) { on_auxiliary_input(event); });
}

void VTGameClient::on_key(const VirtualTerminalClient::VTKeyEvent &event)
{
	if (VirtualTerminalClient::KeyActivationCode::ButtonPressedOrLatched != event.keyEvent)
	{
		return;
	}
	switch (event.objectID)
	{
		case ids::KEY_FORWARD:
			queue_action(Game::Action::Forward);
			break;
		case ids::KEY_BACK:
			queue_action(Game::Action::Back);
			break;
		case ids::KEY_LEFT:
			queue_action(Game::Action::TurnLeft);
			break;
		case ids::KEY_RIGHT:
			queue_action(Game::Action::TurnRight);
			break;
		case ids::KEY_FIRE:
			queue_action(Game::Action::Fire);
			break;
		case ids::KEY_NEW_GAME:
			queue_action(Game::Action::NewGame);
			break;
		default:
			break;
	}
}

void VTGameClient::on_auxiliary_input(const VirtualTerminalClient::AuxiliaryFunctionEvent &event)
{
	const int position = (event.value1 > AXIS_HIGH) ? 1 : ((event.value1 < AXIS_LOW) ? -1 : 0);

	switch (event.function.functionObjectID)
	{
		case ids::AUX_MOVE:
			moveAxis.position = position;
			break;
		case ids::AUX_TURN:
			turnAxis.position = position;
			break;
		case ids::AUX_FIRE:
			if (!fireHeld.exchange(0 != event.value1) && (0 != event.value1))
			{
				queue_action(Game::Action::Fire);
			}
			break;
		default:
			break;
	}
}

void VTGameClient::queue_action(Game::Action action)
{
	const std::lock_guard<std::mutex> lock(actionMutex);
	actions.push_back(action);
}

void VTGameClient::update_axis(Axis &axis, std::uint32_t elapsed_ms, Game::Action positive, Game::Action negative)
{
	const int position = axis.position;

	axis.heldTime_ms += elapsed_ms;
	if ((position != axis.lastPosition) || (axis.heldTime_ms >= AXIS_REPEAT_MS))
	{
		axis.heldTime_ms = 0;
		axis.lastPosition = position;
		if (0 != position)
		{
			queue_action(position > 0 ? positive : negative);
		}
	}
}

void VTGameClient::update(std::uint32_t elapsed_ms)
{
	const bool connected = vt->get_is_connected();

	if (connected && !wasConnected)
	{
		vt->send_execute_macro(ids::MACRO_INIT);
		shownObjects.clear();
		shownHealth = shownAmmo = shownEnemies = -1;
		flashTime_ms = 0;
	}
	wasConnected = connected;
	if (!connected)
	{
		return;
	}

	update_axis(moveAxis, elapsed_ms, Game::Action::Forward, Game::Action::Back);
	update_axis(turnAxis, elapsed_ms, Game::Action::TurnRight, Game::Action::TurnLeft);
	if (flashTime_ms > 0)
	{
		flashTime_ms -= std::min(flashTime_ms, elapsed_ms);
		if (0 == flashTime_ms)
		{
			vt->send_execute_macro(ids::MACRO_FIRE_OFF);
		}
	}
	run_actions();
	game.tick(elapsed_ms);
	draw();
}

void VTGameClient::run_actions()
{
	std::deque<Game::Action> pending;
	{
		const std::lock_guard<std::mutex> lock(actionMutex);
		pending.swap(actions);
	}
	for (const auto action : pending)
	{
		if (game.act(action))
		{
			vt->send_execute_macro(ids::MACRO_FIRE_ON);
			flashTime_ms = FLASH_TIME_MS;
		}
	}
}

void VTGameClient::draw()
{
	const auto visible = game.get_visible_objects();

	// The client waits for the response to each command, so only the changes are sent
	for (const auto objectID : visible)
	{
		if (0 == shownObjects.count(objectID))
		{
			vt->send_hide_show_object(objectID, VirtualTerminalClient::HideShowObjectCommand::ShowObject);
		}
	}
	for (const auto objectID : shownObjects)
	{
		if (0 == visible.count(objectID))
		{
			vt->send_hide_show_object(objectID, VirtualTerminalClient::HideShowObjectCommand::HideObject);
		}
	}
	shownObjects = visible;

	send_value(ids::VAR_HEALTH, game.get_health(), shownHealth);
	send_value(ids::VAR_AMMO, game.get_ammo(), shownAmmo);
	send_value(ids::VAR_ENEMIES, game.get_enemies_alive(), shownEnemies);
}

void VTGameClient::send_value(std::uint16_t objectID, int value, int &lastValue)
{
	if (value != lastValue)
	{
		vt->send_change_numeric_value(objectID, static_cast<std::uint32_t>(value));
		lastValue = value;
	}
}
