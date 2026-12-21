#pragma once

#include "ObjectIDs.hpp"

#include "isobus/isobus/can_partnered_control_function.hpp"
#include "isobus/isobus/isobus_virtual_terminal_client.hpp"

#include <array>
#include <atomic>
#include <deque>
#include <memory>
#include <vector>

/// @brief Shows views one after the other. Each is prepared in the hidden frame, then one command swaps the frames.
class SceneRenderer
{
public:
	/// @brief The drawings of a view, nearest first
	using View = std::vector<std::uint16_t>;

	SceneRenderer(std::shared_ptr<isobus::VirtualTerminalClient> client, std::shared_ptr<isobus::PartneredControlFunction> partnerVT);

	/// @brief Forgets what is shown, for a VT that just loaded the object pool
	void reset();

	/// @brief Adds a view to the ones to show
	/// @param[in] time_ms How long the view before it stays at least
	void show(const View &view, std::uint32_t time_ms = DEFAULT_TIME_MS);

	/// @brief Prepares the view that probably comes next
	void prepare(const View &view);

	void update(std::uint32_t elapsed_ms);

	/// @returns true if all views have been shown
	bool get_is_idle() const;

private:
	struct Frame
	{
		View view;
		std::uint32_t time_ms;
	};

	static constexpr std::uint32_t DEFAULT_TIME_MS = 60;
	static constexpr std::uint32_t RESPONSE_TIMEOUT_MS = 2000;

	static void process_vt_message(const isobus::CANMessage &message, void *parent);

	std::shared_ptr<isobus::VirtualTerminalClient> vt;
	std::array<std::array<std::uint16_t, POINTERS_PER_FRAME>, 2> pointers;
	std::deque<Frame> frames;
	int shownFrame = 0;
	bool isPrepared = false; ///< The first of the frames is in the hidden frame
	std::atomic_bool isSwapping{ false };
	std::uint32_t swapTime_ms = 0; ///< Since the last swap was sent
};
