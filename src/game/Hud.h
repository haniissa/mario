#pragma  once

//-----------------------------------------------
// @file === the on-screen status display
//
// Drawn with the built-in 5x7 bitmap font so the HUD scales cleanly with the
// rest of the pixel art and needs no font file at runtime
//
#include <SDL2/SDL.h>
#include "../game/World.h"

namespace mario{
	class Hud {
		public:
			///Draw the status bar. "viewWidth" is logical screen with so the
			///right-hand fields can be right-aligned.
			static void draw(SDL_Renderer* renderer, const World& world, float viewWidth);

			///Draw the big centred banner used for GAME  OVER / COURSE CLEAR.
			static void drawBanner(SDL_Renderer* renderer, const std::string& line1,
				const std::string& line2, float viewWidth, float viewHeight);
	};
}
