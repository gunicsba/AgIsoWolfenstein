#include "VTGameClient.hpp"
#include "ObjectIDs.hpp"

#include "isobus/isobus/can_stack_logger.hpp"

#include <algorithm>
#include <array>
#include <ctime>
#include <fstream>

using isobus::VirtualTerminalClient;

VTGameClient::VTGameClient(std::shared_ptr<VirtualTerminalClient> client, std::shared_ptr<isobus::PartneredControlFunction> partnerVT) :
  vt(client), renderer(client, partnerVT), keyLights(client)
{
	load_theme();
	vt->get_vt_soft_key_event_dispatcher().add_listener([this](const VirtualTerminalClient::VTKeyEvent &event) { on_key(event); });
	vt->get_auxiliary_function_event_dispatcher().add_listener([this](const VirtualTerminalClient::AuxiliaryFunctionEvent &event) { on_auxiliary_input(event); });
}

void VTGameClient::on_key(const VirtualTerminalClient::VTKeyEvent &event)
{
	keyLights.set_pressed(event.objectID, (VirtualTerminalClient::KeyActivationCode::ButtonPressedOrLatched == event.keyEvent) || (VirtualTerminalClient::KeyActivationCode::ButtonStillHeld == event.keyEvent));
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
			keyLights.set_pressed(ids::KEY_FORWARD, position > 0);
			keyLights.set_pressed(ids::KEY_BACK, position < 0);
			break;
		case ids::AUX_TURN:
			turnAxis.position = position;
			keyLights.set_pressed(ids::KEY_RIGHT, position > 0);
			keyLights.set_pressed(ids::KEY_LEFT, position < 0);
			break;
		case ids::AUX_FIRE:
			press_button(Button::Fire, 0 != event.value1);
			break;
		case ids::AUX_FORWARD:
			press_button(Button::Forward, 0 != event.value1);
			break;
		case ids::AUX_BACK:
			press_button(Button::Back, 0 != event.value1);
			break;
		case ids::AUX_LEFT:
			press_button(Button::Left, 0 != event.value1);
			break;
		case ids::AUX_RIGHT:
			press_button(Button::Right, 0 != event.value1);
			break;
		default:
			break;
	}
}

void VTGameClient::press_button(Button button, bool isPressed)
{
	switch (button)
	{
		case Button::Forward:
			hold_axis(moveAxis, 1, isPressed);
			keyLights.set_pressed(ids::KEY_FORWARD, isPressed);
			break;
		case Button::Back:
			hold_axis(moveAxis, -1, isPressed);
			keyLights.set_pressed(ids::KEY_BACK, isPressed);
			break;
		case Button::Left:
			hold_axis(turnAxis, -1, isPressed);
			keyLights.set_pressed(ids::KEY_LEFT, isPressed);
			break;
		case Button::Right:
			hold_axis(turnAxis, 1, isPressed);
			keyLights.set_pressed(ids::KEY_RIGHT, isPressed);
			break;
		case Button::Fire:
			keyLights.set_pressed(ids::KEY_FIRE, isPressed);
			if (!fireHeld.exchange(isPressed) && isPressed && vt->get_is_connected())
			{
				queue_action(Game::Action::Fire);
			}
			break;
	}
}

void VTGameClient::hold_axis(Axis &axis, int position, bool isPressed)
{
	if (isPressed)
	{
		axis.position = position;
	}
	else
	{
		// The other direction may be held by now
		axis.position.compare_exchange_strong(position, 0);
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
	// The repeated move waits here for the last one to be drawn. In the queue it would get too old.
	if ((position != axis.lastPosition) || ((axis.heldTime_ms >= repeat_ms) && renderer.get_is_idle()))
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
	keyLights.update(elapsed_ms);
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
		vt->send_control_audio_signal(2, 1200, 50, 30);
	}

	const int hitSide = game.tick(elapsed_ms);
	if (hitSide >= 0)
	{
		show_hit(hitSide);
	}
	draw_changes();
	renderer.update(elapsed_ms);
}

void VTGameClient::start()
{
	// The VT only tells the number of its keys, an even number is taken as two columns
	const int keys = vt->get_number_physical_softkeys();
	const bool hasTwoColumns = (0 == (keys % 2)) && (keys >= 2 * LEAST_KEY_ROWS) && (keys <= 2 * MOST_KEY_ROWS);

	vt->send_change_softkey_mask(VirtualTerminalClient::MaskType::DataMask, ids::DATA_MASK, static_cast<std::uint16_t>(hasTwoColumns ? (ids::KEY_MASK_ROWS + keys / 2) : ids::KEY_MASK));
	for (const auto objectID : { ids::GAME_OVER, ids::VICTORY })
	{
		vt->send_hide_show_object(objectID, VirtualTerminalClient::HideShowObjectCommand::HideObject);
	}
	for (int side = 0; side < 4; side++)
	{
		vt->send_hide_show_object(static_cast<std::uint16_t>(ids::HIT + side), VirtualTerminalClient::HideShowObjectCommand::HideObject);
	}
	vt->send_change_numeric_value(ids::SHOT_POINTER, isobus::NULL_OBJECT_ID);
	send_theme();
	renderer.reset();
	keyLights.reset();
	lastView.clear();
	isNextStepPrepared = false;
	isGameOverShown = isVictoryShown = false;
	shownHealth = shownHealthBar = shownAmmo = shownEnemies = shownMinutes = shownSeconds = -1;
	shownDate.clear();
	hitTime_ms = 0;
	shotPicturesLeft = 0;

	LOG_INFO("[Game]: The VT has version " + std::to_string(static_cast<int>(vt->get_connected_vt_version()) + 2) + ", " + std::to_string(keys) + " soft keys and a data mask of " + std::to_string(vt->get_number_x_pixels()) + " pixels");
}

void VTGameClient::show_hit(int side)
{
	const auto objectID = static_cast<std::uint16_t>(ids::HIT + side);

	LOG_INFO("[Game]: Hit from side " + std::to_string(side) + ", health " + std::to_string(game.get_health()));
	if ((hitTime_ms > 0) && (objectID != shownHit))
	{
		vt->send_hide_show_object(shownHit, VirtualTerminalClient::HideShowObjectCommand::HideObject);
	}
	if ((0 == hitTime_ms) || (objectID != shownHit))
	{
		vt->send_hide_show_object(objectID, VirtualTerminalClient::HideShowObjectCommand::ShowObject);
	}
	vt->send_control_audio_signal(2, 740, 90, 50);
	shownHit = objectID;
	hitTime_ms = HIT_TIME_MS;
}

void VTGameClient::update_hit(std::uint32_t elapsed_ms)
{
	if (hitTime_ms > 0)
	{
		hitTime_ms -= std::min(hitTime_ms, elapsed_ms);
		if (0 == hitTime_ms)
		{
			vt->send_hide_show_object(shownHit, VirtualTerminalClient::HideShowObjectCommand::HideObject);
		}
	}
}

void VTGameClient::start_shot()
{
	std::uint16_t frequency_hz = 220;

	firstShotPicture = ids::FLASH;
	shotTime_ms = FLASH_TIME_MS;
	shotPictures = 1;
	if (Game::Theme::Scarecrows != game.get_theme())
	{
		const bool isWrench = Game::Theme::Wrenches == game.get_theme();
		firstShotPicture = isWrench ? ids::WRENCH : ids::SNOWBALL;
		frequency_hz = isWrench ? 880 : 520;
		shotTime_ms = THROW_TIME_MS;
		shotPictures = THROW_PICTURES;
	}
	shotPicturesLeft = shotPictures;
	LOG_INFO("[Game]: Shot, ammunition " + std::to_string(game.get_ammo()) + ", enemies " + std::to_string(game.get_enemies_alive()));
	vt->send_change_numeric_value(ids::SHOT_POINTER, firstShotPicture);
	vt->send_control_audio_signal(1, frequency_hz, 70, 0);
}

void VTGameClient::update_shot(std::uint32_t elapsed_ms)
{
	if (shotPicturesLeft > 0)
	{
		shotTime_ms -= std::min(shotTime_ms, elapsed_ms);
		if (0 == shotTime_ms)
		{
			shotPicturesLeft--;
			shotTime_ms = THROW_TIME_MS;
			vt->send_change_numeric_value(ids::SHOT_POINTER, (shotPicturesLeft > 0) ? static_cast<std::uint32_t>(firstShotPicture + shotPictures - shotPicturesLeft) : isobus::NULL_OBJECT_ID);
		}
	}
}

void VTGameClient::load_theme()
{
	int theme = 0;
	std::ifstream(THEME_FILE) >> theme;
	game.set_theme(((theme > 0) && (theme < NUMBER_OF_THEMES)) ? static_cast<Game::Theme>(theme) : Game::Theme::Scarecrows);
}

void VTGameClient::change_theme()
{
	game.set_theme(static_cast<Game::Theme>((static_cast<int>(game.get_theme()) + 1) % NUMBER_OF_THEMES));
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

	const std::uint32_t time_ms = hasTurned ? TURN_TIME_MS : ((isFullStep && game.is_slanted()) ? SLANTED_STEP_TIME_MS : STEP_TIME_MS);

	// Going back or left is going forward or right from the new place, played in reverse
	std::vector<SceneRenderer::View> views;
	if (isFullStep && (Game::Action::Forward == action))
	{
		views = before.get_step_views();
	}
	else if (isFullStep && (Game::Action::Back == action))
	{
		views = game.get_step_views();
		std::reverse(views.begin(), views.end());
	}
	else if (hasTurned)
	{
		views.push_back((Game::Action::TurnRight == action) ? before.get_turning_view() : game.get_turning_view());
	}
	for (const auto &view : views)
	{
		renderer.show(view, time_ms);
	}
	if (hasStepped || hasTurned)
	{
		lastView = game.get_view();
		renderer.show(lastView, time_ms);
		isNextStepPrepared = false;
		LOG_INFO("[Game]: Player at " + std::to_string(game.get_x()) + "," + std::to_string(game.get_y()) + ", direction " + std::to_string(game.get_direction() * 30) + ", " + std::to_string(views.size() + 1) + " views, the last with " + std::to_string(lastView.size()) + " drawings and " + std::to_string(game.get_enemies_in_view()) + " enemies");
	}
}

void VTGameClient::draw_changes()
{
	const auto view = game.get_view();

	if (view != lastView)
	{
		lastView = view;
		renderer.show(view);
		isNextStepPrepared = false;
	}
	else if (!isNextStepPrepared && renderer.get_is_idle())
	{
		// Walking on is the most likely next move
		renderer.prepare(game.get_step_views().front());
		isNextStepPrepared = true;
	}

	show_message(ids::GAME_OVER, Game::State::Lost == game.get_state(), isGameOverShown);
	show_message(ids::VICTORY, Game::State::Won == game.get_state(), isVictoryShown);
	send_value(ids::VAR_HEALTH, game.get_health(), shownHealth);
	send_value(ids::HEALTH_BAR_POINTER, ids::HEALTH_BAR + get_health_colour(game.get_health()), shownHealthBar);
	send_value(ids::VAR_AMMO, game.get_ammo(), shownAmmo);
	send_value(ids::VAR_ENEMIES, game.get_enemies_alive(), shownEnemies);
	send_value(ids::VAR_MINUTES, static_cast<int>(game.get_play_time_ms() / 60000U % 100U), shownMinutes);
	send_value(ids::VAR_SECONDS, static_cast<int>(game.get_play_time_ms() / 1000U % 60U), shownSeconds);
	send_date();
}

void VTGameClient::show_message(std::uint16_t objectID, bool visible, bool &isShown)
{
	if (visible != isShown)
	{
		vt->send_hide_show_object(objectID, visible ? VirtualTerminalClient::HideShowObjectCommand::ShowObject : VirtualTerminalClient::HideShowObjectCommand::HideObject);
		isShown = visible;
	}
}

int VTGameClient::get_health_colour(int health)
{
	constexpr int RED = 0;
	constexpr int YELLOW = 1;
	constexpr int GREEN = 2;

	return (health > GOOD_HEALTH) ? GREEN : ((health < LOW_HEALTH) ? RED : YELLOW);
}

void VTGameClient::send_date()
{
	const std::time_t now = std::time(nullptr);
	std::array<char, 17> date = {}; // As long as the string in the object pool, and the terminator

	std::strftime(date.data(), date.size(), "%Y-%m-%d %H:%M", std::localtime(&now));
	if (shownDate != date.data())
	{
		shownDate = date.data();
		vt->send_change_string_value(ids::DATE, shownDate);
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
