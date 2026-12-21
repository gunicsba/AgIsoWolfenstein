#include "VTGameClient.hpp"
#include "ObjectIDs.hpp"

#include <algorithm>
#include <fstream>

using isobus::VirtualTerminalClient;

VTGameClient::VTGameClient(std::shared_ptr<VirtualTerminalClient> client, std::shared_ptr<isobus::PartneredControlFunction> partnerVT) :
  vt(client), renderer(client, partnerVT)
{
	load_theme();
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
		case ids::KEY_FIRE_2:
			queue_action(Game::Action::Fire);
			break;
		case ids::KEY_THEME:
			isThemeChangeRequested = true;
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

	// Only the last move waits, so that the player stops soon after the last press
	if (is_move(action))
	{
		actions.erase(std::remove_if(actions.begin(), actions.end(), is_move), actions.end());
		moveWaitTime_ms = 0;
	}
	actions.push_back(action);
}

bool VTGameClient::is_move(Game::Action action)
{
	return (Game::Action::Fire != action) && (Game::Action::NewGame != action);
}

void VTGameClient::forget_old_move(std::uint32_t elapsed_ms)
{
	const std::lock_guard<std::mutex> lock(actionMutex);

	moveWaitTime_ms += elapsed_ms;
	if (moveWaitTime_ms > MOVE_WAIT_TIME_MS)
	{
		actions.erase(std::remove_if(actions.begin(), actions.end(), is_move), actions.end());
	}
}

void VTGameClient::update_axis(Axis &axis, std::uint32_t elapsed_ms, std::uint32_t repeat_ms, Game::Action positive, Game::Action negative)
{
	const int position = axis.position;

	axis.heldTime_ms += elapsed_ms;
	if ((position != axis.lastPosition) || (axis.heldTime_ms >= repeat_ms))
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
		start();
	}
	wasConnected = connected;
	if (!connected)
	{
		return;
	}

	update_axis(moveAxis, elapsed_ms, MOVE_REPEAT_MS, Game::Action::Forward, Game::Action::Back);
	update_axis(turnAxis, elapsed_ms, TURN_REPEAT_MS, Game::Action::TurnRight, Game::Action::TurnLeft);
	update_shot(elapsed_ms);
	update_hit(elapsed_ms);
	if (isThemeChangeRequested.exchange(false))
	{
		change_theme();
	}
	run_actions();
	forget_old_move(elapsed_ms);
	if (game.take_pickup_event())
	{
		vt->send_execute_macro(ids::MACRO_PICK_UP);
	}

	const int hitSide = game.tick(elapsed_ms);
	if (hitSide >= 0)
	{
		vt->send_execute_macro(static_cast<std::uint16_t>(ids::MACRO_HIT + hitSide));
		hitTime_ms = HIT_TIME_MS;
	}
	draw_changes();
	renderer.update(elapsed_ms);
}

void VTGameClient::start()
{
	constexpr std::uint8_t KEYS_IN_TWO_COLUMNS = 12;
	const bool hasTwoColumns = vt->get_number_physical_softkeys() >= KEYS_IN_TWO_COLUMNS;

	vt->send_change_softkey_mask(VirtualTerminalClient::MaskType::DataMask, ids::DATA_MASK, hasTwoColumns ? ids::KEY_MASK_12 : ids::KEY_MASK);
	vt->send_execute_macro(ids::MACRO_INIT);
	send_theme();
	renderer.reset();
	lastView.clear();
	isNextStepPrepared = false;
	isGameOverShown = isVictoryShown = false;
	shownHealth = shownAmmo = shownEnemies = -1;
	hitTime_ms = 0;
	shotPicturesLeft = 0;
}

void VTGameClient::update_hit(std::uint32_t elapsed_ms)
{
	if (hitTime_ms > 0)
	{
		hitTime_ms -= std::min(hitTime_ms, elapsed_ms);
		if (0 == hitTime_ms)
		{
			vt->send_execute_macro(ids::MACRO_HIT_OFF);
		}
	}
}

void VTGameClient::start_shot()
{
	const bool isSnowball = Game::Theme::Snowballs == game.get_theme();

	vt->send_execute_macro(isSnowball ? ids::MACRO_THROW : ids::MACRO_FIRE);
	shotTime_ms = isSnowball ? SNOWBALL_TIME_MS : FLASH_TIME_MS;
	shotPicturesLeft = isSnowball ? SNOWBALL_PICTURES : 1;
}

void VTGameClient::update_shot(std::uint32_t elapsed_ms)
{
	if (shotPicturesLeft > 0)
	{
		shotTime_ms -= std::min(shotTime_ms, elapsed_ms);
		if (0 == shotTime_ms)
		{
			shotPicturesLeft--;
			shotTime_ms = SNOWBALL_TIME_MS;
			vt->send_change_numeric_value(ids::SHOT_POINTER, (shotPicturesLeft > 0) ? static_cast<std::uint32_t>(ids::SNOWBALL + SNOWBALL_PICTURES - shotPicturesLeft) : isobus::NULL_OBJECT_ID);
		}
	}
}

void VTGameClient::load_theme()
{
	int theme = 0;
	std::ifstream(THEME_FILE) >> theme;
	game.set_theme((1 == theme) ? Game::Theme::Snowballs : Game::Theme::Scarecrows);
}

void VTGameClient::change_theme()
{
	game.set_theme((Game::Theme::Scarecrows == game.get_theme()) ? Game::Theme::Snowballs : Game::Theme::Scarecrows);
	std::ofstream(THEME_FILE) << static_cast<int>(game.get_theme());
	send_theme();
}

void VTGameClient::send_theme()
{
	const int theme = static_cast<int>(game.get_theme());

	vt->send_change_numeric_value(ids::BACKGROUND_POINTER, static_cast<std::uint32_t>(ids::BACKGROUND + theme));
	vt->send_change_numeric_value(ids::WEAPON_POINTER, static_cast<std::uint32_t>(ids::WEAPON + theme));
}

bool VTGameClient::take_action(Game::Action &action)
{
	const std::lock_guard<std::mutex> lock(actionMutex);
	const bool canMove = renderer.get_is_idle();

	// Shooting doesn't wait for a move to finish
	for (auto it = actions.begin(); it != actions.end(); it++)
	{
		if (canMove || !is_move(*it))
		{
			action = *it;
			actions.erase(it);
			return true;
		}
	}
	return false;
}

void VTGameClient::run_actions()
{
	Game::Action action;

	while (take_action(action))
	{
		if (Game::Action::Fire == action)
		{
			if (game.act(action))
			{
				start_shot();
			}
		}
		else
		{
			run_move(action);
		}
	}
}

void VTGameClient::run_move(Game::Action action)
{
	const Game before = game;
	game.act(action);

	const bool hasStepped = Game::Step::None != game.get_last_step();
	const bool isFullStep = Game::Step::Full == game.get_last_step();
	const bool hasTurned = before.get_direction() != game.get_direction();

	// Going back or left is going forward or right from the new place, played in reverse
	if (isFullStep && (Game::Action::Forward == action))
	{
		renderer.show(before.get_view(Game::Phase::OneThirdAhead));
		renderer.show(before.get_view(Game::Phase::TwoThirdsAhead));
	}
	else if (isFullStep && (Game::Action::Back == action))
	{
		renderer.show(game.get_view(Game::Phase::TwoThirdsAhead));
		renderer.show(game.get_view(Game::Phase::OneThirdAhead));
	}
	else if (hasTurned && (Game::Action::TurnRight == action))
	{
		renderer.show(before.get_view(Game::Phase::TurningRight));
	}
	else if (hasTurned && (Game::Action::TurnLeft == action))
	{
		renderer.show(game.get_view(Game::Phase::TurningRight));
	}
	if (hasStepped || hasTurned)
	{
		lastView = game.get_view(Game::Phase::Rest);
		renderer.show(lastView);
		isNextStepPrepared = false;
	}
}

void VTGameClient::draw_changes()
{
	const auto view = game.get_view(Game::Phase::Rest);

	if (view != lastView)
	{
		lastView = view;
		renderer.show(view);
		isNextStepPrepared = false;
	}
	else if (!isNextStepPrepared && renderer.get_is_idle())
	{
		// Walking on is the most likely next move
		renderer.prepare(game.get_view(Game::Phase::OneThirdAhead));
		isNextStepPrepared = true;
	}

	show_message(ids::GAME_OVER, Game::State::Lost == game.get_state(), isGameOverShown);
	show_message(ids::VICTORY, Game::State::Won == game.get_state(), isVictoryShown);
	send_value(ids::VAR_HEALTH, game.get_health(), shownHealth);
	send_value(ids::VAR_AMMO, game.get_ammo(), shownAmmo);
	send_value(ids::VAR_ENEMIES, game.get_enemies_alive(), shownEnemies);
}

void VTGameClient::show_message(std::uint16_t objectID, bool visible, bool &isShown)
{
	if (visible != isShown)
	{
		vt->send_hide_show_object(objectID, visible ? VirtualTerminalClient::HideShowObjectCommand::ShowObject : VirtualTerminalClient::HideShowObjectCommand::HideObject);
		isShown = visible;
	}
}

void VTGameClient::send_value(std::uint16_t objectID, int value, int &lastValue)
{
	if (value != lastValue)
	{
		vt->send_change_numeric_value(objectID, static_cast<std::uint32_t>(value));
		lastValue = value;
	}
}
