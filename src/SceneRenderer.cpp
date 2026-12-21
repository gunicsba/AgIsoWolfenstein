#include "SceneRenderer.hpp"

#include "isobus/isobus/can_general_parameter_group_numbers.hpp"

#include <algorithm>

SceneRenderer::SceneRenderer(std::shared_ptr<isobus::VirtualTerminalClient> client, std::shared_ptr<isobus::PartneredControlFunction> partnerVT) :
  vt(client)
{
	reset();
	partnerVT->add_parameter_group_number_callback(static_cast<std::uint32_t>(isobus::CANLibParameterGroupNumber::VirtualTerminalToECU), process_vt_message, this);
}

void SceneRenderer::reset()
{
	for (auto &frame : pointers)
	{
		frame.fill(isobus::NULL_OBJECT_ID);
	}
	views.clear();
	shownFrame = 0;
	isPrepared = false;
	isSwapping = false;
	swapTime_ms = 0;
}

void SceneRenderer::show(const View &view)
{
	views.push_back(view);
}

void SceneRenderer::prepare(const View &view)
{
	const int frame = 1 - shownFrame;

	// The pointers are drawn in order, so the nearest drawing goes to the last one
	for (int i = 0; i < POINTERS_PER_FRAME; i++)
	{
		const std::uint16_t drawing = (i < static_cast<int>(view.size())) ? view[i] : isobus::NULL_OBJECT_ID;
		const int pointer = POINTERS_PER_FRAME - 1 - i;

		if (drawing != pointers[frame][pointer])
		{
			vt->send_change_numeric_value(static_cast<std::uint16_t>(ids::POINTER_BASE + frame * POINTERS_PER_FRAME + pointer), drawing);
			pointers[frame][pointer] = drawing;
		}
	}
}

void SceneRenderer::update(std::uint32_t elapsed_ms)
{
	swapTime_ms += elapsed_ms;
	if (isSwapping && (swapTime_ms >= RESPONSE_TIMEOUT_MS))
	{
		isSwapping = false;
	}
	if (isSwapping || views.empty())
	{
		return;
	}
	if (!isPrepared)
	{
		prepare(views.front());
		isPrepared = true;
	}
	if (swapTime_ms >= MIN_FRAME_TIME_MS)
	{
		shownFrame = 1 - shownFrame;
		isSwapping = true;
		swapTime_ms = 0;
		vt->send_change_numeric_value(ids::FRAME_POINTER, static_cast<std::uint32_t>(ids::FRAME + shownFrame));
		views.pop_front();
		isPrepared = false;
	}
}

bool SceneRenderer::get_is_idle() const
{
	return views.empty() && !isSwapping;
}

void SceneRenderer::process_vt_message(const isobus::CANMessage &message, void *parent)
{
	constexpr std::uint8_t CHANGE_NUMERIC_VALUE_RESPONSE = 0xA8;

	if ((message.get_data_length() >= 3) &&
	    (CHANGE_NUMERIC_VALUE_RESPONSE == message.get_uint8_at(0)) &&
	    (ids::FRAME_POINTER == message.get_uint16_at(1)))
	{
		static_cast<SceneRenderer *>(parent)->isSwapping = false;
	}
}
