#pragma once

//-----------------------------------------
// @file Input.h --action-base input
//
// The game never asks "is the A key down?"; it asks "is Jump held?" . That
//indirection means the key bindings live in exactly one place, and swapping in
//a gamepad later touches only this file.
//
//Three queries per actions:
// held() -- down right now
// pressed() -- went down this frame (edge)
//released()  -- come up this frame (edge)
//------------------------------------------

#include <SDL2/SDL.h>
#include <array>
#include <cstddef>

namespace mario{
	enum class Action:std::size_t{
		Left,
		Right,
		Up,
		Down,
		Jump,
		Run,
		Fire,
		Start,
		Mute,
		Fullscreen,
		DebugToggle,
		Count,
	};
	class Input{
		public:
			///Begin a new frame : copies current state into previous.
			void beginFrame();

			///Feed one SDL event. Returns false if the event asks the game to quit.
			bool handleEvent(const SDL_Event& event);

			///Call once per frame after all events have been pumped.
			void endFrame();

			bool held(Action a) const {return current_[index(a)];}
			bool pressed(Action a) const {
				return current_[index(a)] and !previous_[index(a)];
			}
			bool released(Action a) const {
				return !current_[index(a)] and previous_[index(a)];
			}
			///Horizontal axis in [-1, 1], built from Left/Right.
			float moveAxis() const;

			bool quitRequested() const {return quit_;}
			void requresQuit(){quit_ = true;}


			///Force on action on or off for the current frame. Used by the scripted
			///demo mode and by autmoated screenshot capture, where there is no human
			///at the keyboard
			void forceHeld(Action a, bool held) {current_[index(a)] = held;}
		private:
			static constexpr std::size_t kCount = static_cast<std::size_t>(Action::Count);
			static std::size_t index(Action a) {return static_cast<std::size_t>(a);}

			std::array<bool, kCount> current_{};
			std::array<bool, kCount> previous_{};
			bool quit_{false};

			///Map onSDL scancode onto a game action, Returns false if unbound
			static bool mapScancode(SDL_Scancode scancode, Action& out);
	};
} // namespace mario
